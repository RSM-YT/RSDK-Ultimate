#include "RetroEngine.hpp"
#include "VideoFFmpeg.hpp"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <errno.h>
#include <memory>
#include <mutex>
#include <system_error>
#include <thread>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/error.h>
#include <libavutil/imgutils.h>
#include <libavutil/mathematics.h>
#include <libavutil/samplefmt.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

namespace {

constexpr int AUDIO_SAMPLE_RATE = 48000;
constexpr uint32_t FALLBACK_FRAME_DURATION_MS = 33;
constexpr int MAX_BUFFERED_VIDEO_FRAMES = 8;
constexpr size_t MAX_BUFFERED_VIDEO_BYTES = 64 * 1024 * 1024;
constexpr size_t MAX_BUFFERED_AUDIO_FRAMES = AUDIO_SAMPLE_RATE * 5;
constexpr int64_t MAX_VIDEO_PIXELS = 16 * 1024 * 1024;

struct FFmpegDecoder {
    void *userdata = nullptr;
    FFmpegReadCallback read = nullptr;
    FFmpegSeekCallback seek = nullptr;
    FFmpegCloseCallback close = nullptr;

    AVIOContext *io = nullptr;
    AVFormatContext *format = nullptr;
    AVCodecContext *videoCodec = nullptr;
    AVCodecContext *audioCodec = nullptr;
    SwsContext *scaler = nullptr;
    SwrContext *resampler = nullptr;
    int videoStream = -1;
    int audioStream = -1;
    int64_t videoStartMs = AV_NOPTS_VALUE;
    uint32_t nextVideoMs = 0;

    std::atomic<bool> stop{ false };
    std::atomic<bool> finished{ false };
    std::thread worker;
    std::mutex mutex;
    std::condition_variable frameAvailable;
    std::deque<FFmpegVideoFrame> videoFrames;
    size_t bufferedVideoBytes = 0;
    std::deque<std::vector<float>> audioFrames;
    size_t bufferedAudioFrames = 0;
    bool audioOverflowLogged = false;
    bool invalidDataLogged = false;
};

std::unique_ptr<FFmpegDecoder> decoder;

int ReadPacket(void *opaque, uint8_t *buffer, int bufferSize)
{
    FFmpegDecoder *state = static_cast<FFmpegDecoder *>(opaque);
    const int bytesRead  = state->read(state->userdata, buffer, bufferSize);
    return bytesRead > 0 ? bytesRead : AVERROR_EOF;
}

int64_t SeekPacket(void *opaque, int64_t offset, int whence)
{
    FFmpegDecoder *state = static_cast<FFmpegDecoder *>(opaque);
    return state->seek ? state->seek(state->userdata, offset, whence) : AVERROR(ENOSYS);
}

void ReleaseDecoder(FFmpegDecoder &state)
{
    if (state.worker.joinable()) {
        state.stop = true;
        state.frameAvailable.notify_all();
        state.worker.join();
    }

    sws_freeContext(state.scaler);
    swr_free(&state.resampler);
    avcodec_free_context(&state.videoCodec);
    avcodec_free_context(&state.audioCodec);
    if (state.format)
        avformat_close_input(&state.format);
    if (state.io)
        avio_context_free(&state.io);
    if (state.close)
        state.close(state.userdata);
}

bool QueueVideoFrame(FFmpegDecoder &state, AVFrame *decoded)
{
    if (decoded->width <= 0 || decoded->height <= 0 || static_cast<int64_t>(decoded->width) * decoded->height > MAX_VIDEO_PIXELS) {
        PrintLog("Video frame dimensions are outside the supported range: %dx%d.", decoded->width, decoded->height);
        return false;
    }

    FFmpegVideoFrame frame;
    frame.width  = decoded->width;
    frame.height = decoded->height;
    frame.pixels.resize(static_cast<size_t>(frame.width) * frame.height * 4);

    state.scaler = sws_getCachedContext(state.scaler, frame.width, frame.height, static_cast<AVPixelFormat>(decoded->format), frame.width,
                                        frame.height, AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (!state.scaler) {
        PrintLog("Failed to initialize FFmpeg video pixel conversion.");
        return false;
    }

    uint8_t *destination[] = { frame.pixels.data(), nullptr, nullptr, nullptr };
    int destinationStride[] = { frame.width * 4, 0, 0, 0 };
    const int convertedRows = sws_scale(state.scaler, decoded->data, decoded->linesize, 0, frame.height, destination, destinationStride);
    if (convertedRows != frame.height) {
        PrintLog("FFmpeg video pixel conversion produced %d of %d rows.", convertedRows, frame.height);
        return false;
    }

    const AVStream *stream = state.format->streams[state.videoStream];
    if (decoded->best_effort_timestamp != AV_NOPTS_VALUE) {
        const int64_t timestampMs = av_rescale_q(decoded->best_effort_timestamp, stream->time_base, AVRational{ 1, 1000 });
        if (state.videoStartMs == AV_NOPTS_VALUE)
            state.videoStartMs = timestampMs;
        frame.playms = static_cast<uint32_t>(std::max<int64_t>(0, timestampMs - state.videoStartMs));
        state.nextVideoMs = frame.playms + FALLBACK_FRAME_DURATION_MS;
    }
    else {
        frame.playms = state.nextVideoMs;
        state.nextVideoMs += FALLBACK_FRAME_DURATION_MS;
    }

    std::unique_lock<std::mutex> lock(state.mutex);
    state.frameAvailable.wait(lock, [&state, &frame] {
        return state.stop || (state.videoFrames.size() < MAX_BUFFERED_VIDEO_FRAMES
                             && state.bufferedVideoBytes + frame.pixels.size() <= MAX_BUFFERED_VIDEO_BYTES);
    });
    if (state.stop)
        return false;
    state.bufferedVideoBytes += frame.pixels.size();
    state.videoFrames.emplace_back(std::move(frame));
    state.frameAvailable.notify_all();
    return true;
}

bool QueueAudioSamples(FFmpegDecoder &state, std::vector<float> samples)
{
    if (samples.empty())
        return true;

    const size_t frames = samples.size() / 2;
    bool overflow = false;
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        if (state.bufferedAudioFrames + frames <= MAX_BUFFERED_AUDIO_FRAMES) {
            state.bufferedAudioFrames += frames;
            state.audioFrames.emplace_back(std::move(samples));
        }
        else if (!state.audioOverflowLogged) {
            state.audioOverflowLogged = true;
            overflow = true;
        }
    }
    if (overflow)
        PrintLog("Video audio buffer full; dropping audio samples.");
    return true;
}

bool QueueAudioFrame(FFmpegDecoder &state, AVFrame *decoded)
{
    if (!state.resampler || decoded->nb_samples <= 0)
        return true;

    const int outputCapacity = static_cast<int>(av_rescale_rnd(
        swr_get_delay(state.resampler, state.audioCodec->sample_rate) + decoded->nb_samples, AUDIO_SAMPLE_RATE,
        state.audioCodec->sample_rate, AV_ROUND_UP));
    if (outputCapacity <= 0)
        return true;

    std::vector<float> samples(static_cast<size_t>(outputCapacity) * 2);
    uint8_t *output[] = { reinterpret_cast<uint8_t *>(samples.data()) };
    const int converted = swr_convert(state.resampler, output, outputCapacity, const_cast<const uint8_t **>(decoded->extended_data), decoded->nb_samples);
    if (converted < 0) {
        char errorMessage[AV_ERROR_MAX_STRING_SIZE] = {};
        av_strerror(converted, errorMessage, sizeof(errorMessage));
        PrintLog("Failed to convert FFmpeg video audio: %s (%d).", errorMessage, converted);
        return false;
    }
    samples.resize(static_cast<size_t>(converted) * 2);
    return QueueAudioSamples(state, std::move(samples));
}

bool DrainDecoder(FFmpegDecoder &state, AVCodecContext *codec, AVFrame *frame, bool isVideo)
{
    while (!state.stop) {
        const int result = avcodec_receive_frame(codec, frame);
        if (result == AVERROR(EAGAIN) || result == AVERROR_EOF)
            break;
        if (result == AVERROR_INVALIDDATA) {
            if (!state.invalidDataLogged) {
                PrintLog("Skipping corrupt FFmpeg %s frame.", isVideo ? "video" : "audio");
                state.invalidDataLogged = true;
            }
            av_frame_unref(frame);
            return true;
        }
        if (result < 0) {
            char errorMessage[AV_ERROR_MAX_STRING_SIZE] = {};
            av_strerror(result, errorMessage, sizeof(errorMessage));
            PrintLog("Failed to receive FFmpeg %s frame: %s (%d).", isVideo ? "video" : "audio", errorMessage, result);
            return false;
        }

        const bool queued = isVideo ? QueueVideoFrame(state, frame) : QueueAudioFrame(state, frame);
        av_frame_unref(frame);
        if (!queued)
            return false;
    }
    return true;
}

bool DecodePacket(FFmpegDecoder &state, AVCodecContext *codec, AVPacket *packet, AVFrame *frame, bool isVideo)
{
    int result = avcodec_send_packet(codec, packet);
    if (result == AVERROR(EAGAIN)) {
        if (!DrainDecoder(state, codec, frame, isVideo))
            return false;
        result = avcodec_send_packet(codec, packet);
    }
    if (result == AVERROR_INVALIDDATA) {
        if (!state.invalidDataLogged) {
            PrintLog("Skipping corrupt FFmpeg %s packet.", isVideo ? "video" : "audio");
            state.invalidDataLogged = true;
        }
        return true;
    }
    if (result < 0 && result != AVERROR_EOF) {
        char errorMessage[AV_ERROR_MAX_STRING_SIZE] = {};
        av_strerror(result, errorMessage, sizeof(errorMessage));
        PrintLog("Failed to submit FFmpeg %s packet: %s (%d).", isVideo ? "video" : "audio", errorMessage, result);
        return false;
    }
    return result == AVERROR_EOF || DrainDecoder(state, codec, frame, isVideo);
}

bool FlushAudioResampler(FFmpegDecoder &state)
{
    if (!state.resampler || !state.audioCodec)
        return true;

    while (true) {
        const int outputCapacity = static_cast<int>(av_rescale_rnd(swr_get_delay(state.resampler, state.audioCodec->sample_rate),
                                                                   AUDIO_SAMPLE_RATE, state.audioCodec->sample_rate, AV_ROUND_UP));
        if (outputCapacity <= 0)
            return true;

        std::vector<float> samples(static_cast<size_t>(outputCapacity) * 2);
        uint8_t *output[] = { reinterpret_cast<uint8_t *>(samples.data()) };
        const int converted = swr_convert(state.resampler, output, outputCapacity, nullptr, 0);
        if (converted < 0)
            return false;
        if (converted == 0)
            return true;

        samples.resize(static_cast<size_t>(converted) * 2);
        if (!QueueAudioSamples(state, std::move(samples)))
            return false;
    }
}

void DecodeThread(FFmpegDecoder *state)
{
    AVPacket *packet = av_packet_alloc();
    AVFrame *frame   = av_frame_alloc();
    if (!packet || !frame) {
        PrintLog("Failed to allocate FFmpeg frame buffers.");
        av_packet_free(&packet);
        av_frame_free(&frame);
        state->finished = true;
        state->frameAvailable.notify_all();
        return;
    }

    int readResult = 0;
    bool decodeFailed = false;
    bool audioDecodeFailed = false;
    while (!state->stop && (readResult = av_read_frame(state->format, packet)) >= 0) {
        bool success = true;
        if (packet->stream_index == state->videoStream)
            success = DecodePacket(*state, state->videoCodec, packet, frame, true);
        else if (packet->stream_index == state->audioStream && !audioDecodeFailed) {
            success = DecodePacket(*state, state->audioCodec, packet, frame, false);
            if (!success) {
                PrintLog("Video audio decoding failed; continuing without audio.");
                audioDecodeFailed = true;
                success = true;
            }
        }

        av_packet_unref(packet);
        if (!success) {
            PrintLog("Video packet decoding failed.");
            decodeFailed = true;
            break;
        }
    }

    if (!state->stop && readResult < 0 && readResult != AVERROR_EOF)
        PrintLog("Failed while reading video stream.");

    if (!state->stop && !decodeFailed) {
        if (!DecodePacket(*state, state->videoCodec, nullptr, frame, true))
            PrintLog("Failed to flush video decoder.");
        if (state->audioCodec && !audioDecodeFailed) {
            if (!DecodePacket(*state, state->audioCodec, nullptr, frame, false))
                PrintLog("Failed to flush video audio decoder.");
            if (!FlushAudioResampler(*state))
                PrintLog("Failed to flush video audio resampler.");
        }
    }

    av_packet_free(&packet);
    av_frame_free(&frame);
    state->finished = true;
    state->frameAvailable.notify_all();
}

bool OpenCodec(AVFormatContext *format, int streamIndex, AVCodecContext **codecContext)
{
    const AVCodecParameters *parameters = format->streams[streamIndex]->codecpar;
    const AVCodec *codec                  = avcodec_find_decoder(parameters->codec_id);
    if (!codec)
        return false;

    *codecContext = avcodec_alloc_context3(codec);
    if (!*codecContext)
        return false;
    if (avcodec_parameters_to_context(*codecContext, parameters) < 0 || avcodec_open2(*codecContext, codec, nullptr) < 0) {
        avcodec_free_context(codecContext);
        return false;
    }
    return true;
}

bool InitializeResampler(FFmpegDecoder &state)
{
    if (!state.audioCodec || state.audioCodec->sample_rate <= 0)
        return false;

#if LIBAVUTIL_VERSION_MAJOR >= 57
    AVChannelLayout outputLayout = AV_CHANNEL_LAYOUT_STEREO;
    AVChannelLayout inputLayout{};
    if (state.audioCodec->ch_layout.nb_channels > 0) {
        if (av_channel_layout_copy(&inputLayout, &state.audioCodec->ch_layout) < 0) {
            av_channel_layout_uninit(&inputLayout);
            return false;
        }
    }
    else {
        av_channel_layout_default(&inputLayout, 2);
    }

    const int result = swr_alloc_set_opts2(&state.resampler, &outputLayout, AV_SAMPLE_FMT_FLT, AUDIO_SAMPLE_RATE, &inputLayout,
                                           state.audioCodec->sample_fmt, state.audioCodec->sample_rate, 0, nullptr);
    av_channel_layout_uninit(&inputLayout);
    if (result < 0)
        return false;
#else
    const int64_t inputLayout = state.audioCodec->channel_layout ? state.audioCodec->channel_layout : AV_CH_LAYOUT_STEREO;
    state.resampler           = swr_alloc_set_opts(nullptr, AV_CH_LAYOUT_STEREO, AV_SAMPLE_FMT_FLT, AUDIO_SAMPLE_RATE, inputLayout,
                                                   state.audioCodec->sample_fmt, state.audioCodec->sample_rate, 0, nullptr);
    if (!state.resampler)
        return false;
#endif

    return swr_init(state.resampler) >= 0;
}

}

bool StartFFmpegVideo(void *userdata, FFmpegReadCallback read, FFmpegSeekCallback seek, FFmpegCloseCallback close, unsigned int audioTrack)
{
    if (!userdata || !read || !close)
        return false;

    StopFFmpegVideo();
    auto state  = std::make_unique<FFmpegDecoder>();
    state->userdata = userdata;
    state->read = read;
    state->seek = seek;
    state->close = close;

    constexpr int ioBufferSize = 32768;
    uint8_t *ioBuffer = static_cast<uint8_t *>(av_malloc(ioBufferSize));
    if (!ioBuffer) {
        ReleaseDecoder(*state);
        return false;
    }
    state->io = avio_alloc_context(ioBuffer, ioBufferSize, 0, state.get(), ReadPacket, nullptr, SeekPacket);
    if (!state->io) {
        av_free(ioBuffer);
        ReleaseDecoder(*state);
        return false;
    }

    state->format = avformat_alloc_context();
    if (!state->format) {
        ReleaseDecoder(*state);
        return false;
    }
    state->format->pb    = state->io;
    state->format->flags |= AVFMT_FLAG_CUSTOM_IO;
    if (avformat_open_input(&state->format, nullptr, nullptr, nullptr) < 0 || avformat_find_stream_info(state->format, nullptr) < 0) {
        PrintLog("Failed to open video container.");
        ReleaseDecoder(*state);
        return false;
    }

    unsigned int audioStreamIndex = 0;
    unsigned int audioStreamCount = 0;
    for (unsigned int i = 0; i < state->format->nb_streams; ++i) {
        const AVMediaType type = state->format->streams[i]->codecpar->codec_type;
        if (type == AVMEDIA_TYPE_VIDEO && state->videoStream < 0)
            state->videoStream = static_cast<int>(i);
        else if (type == AVMEDIA_TYPE_AUDIO) {
            if (audioStreamIndex++ == audioTrack)
                state->audioStream = static_cast<int>(i);
            ++audioStreamCount;
        }
    }
    if (state->audioStream < 0 && audioStreamCount > 0)
        PrintLog("Requested video audio track %u was not found; continuing without audio.", audioTrack);

    if (state->videoStream < 0 || !OpenCodec(state->format, state->videoStream, &state->videoCodec)) {
        PrintLog("No supported video stream found.");
        ReleaseDecoder(*state);
        return false;
    }

    if (state->audioStream >= 0) {
        if (!OpenCodec(state->format, state->audioStream, &state->audioCodec) || !InitializeResampler(*state)) {
            avcodec_free_context(&state->audioCodec);
            state->audioStream = -1;
            PrintLog("Video audio is unavailable; continuing without audio.");
        }
    }

    decoder = std::move(state);
    try {
        decoder->worker = std::thread(DecodeThread, decoder.get());
    }
    catch (const std::system_error &error) {
        PrintLog("Failed to start video decoder thread: %s", error.what());
        StopFFmpegVideo();
        return false;
    }
    return true;
}

bool GetFFmpegVideoFrame(FFmpegVideoFrame &frame)
{
    if (!decoder)
        return false;

    std::lock_guard<std::mutex> lock(decoder->mutex);
    if (decoder->videoFrames.empty())
        return false;
    frame = std::move(decoder->videoFrames.front());
    decoder->bufferedVideoBytes -= frame.pixels.size();
    decoder->videoFrames.pop_front();
    decoder->frameAvailable.notify_all();
    return true;
}

bool GetFFmpegVideoAudio(std::vector<float> &samples)
{
    if (!decoder)
        return false;

    std::lock_guard<std::mutex> lock(decoder->mutex);
    if (decoder->audioFrames.empty())
        return false;
    samples = std::move(decoder->audioFrames.front());
    decoder->audioFrames.pop_front();
    decoder->bufferedAudioFrames -= samples.size() / 2;
    return true;
}

bool IsFFmpegVideoDecoding()
{
    return decoder && !decoder->finished;
}

bool IsFFmpegVideoActive()
{
    return decoder != nullptr;
}

bool HasFFmpegVideoAudio()
{
    return decoder && decoder->audioStream >= 0;
}

void StopFFmpegVideo()
{
    if (!decoder)
        return;
    ReleaseDecoder(*decoder);
    decoder.reset();
}
