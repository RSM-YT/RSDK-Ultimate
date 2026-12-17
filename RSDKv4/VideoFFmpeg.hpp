#ifndef VIDEO_FFMPEG_H
#define VIDEO_FFMPEG_H

#include <cstdint>
#include <vector>

struct FFmpegVideoFrame {
    uint32_t playms = 0;
    int width       = 0;
    int height      = 0;
    std::vector<uint8_t> pixels;
};

using FFmpegReadCallback  = int (*)(void *userdata, uint8_t *buffer, int bufferSize);
using FFmpegSeekCallback  = int64_t (*)(void *userdata, int64_t offset, int whence);
using FFmpegCloseCallback = void (*)(void *userdata);

bool StartFFmpegVideo(void *userdata, FFmpegReadCallback read, FFmpegSeekCallback seek, FFmpegCloseCallback close, unsigned int audioTrack);
bool GetFFmpegVideoFrame(FFmpegVideoFrame &frame);
bool GetFFmpegVideoAudio(std::vector<float> &samples);
bool IsFFmpegVideoActive();
bool HasFFmpegVideoAudio();
bool IsFFmpegVideoDecoding();
void StopFFmpegVideo();

#endif
