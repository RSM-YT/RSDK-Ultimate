#include "RetroEngine.hpp"
#include <string>
#include <utility>
#include <vector>
#if RETRO_USE_FFMPEG
#include "VideoFFmpeg.hpp"
extern "C" {
#include <libavformat/avio.h>
}
#endif

enum VideoStatus {
    VIDEOSTATUS_NOTPLAYING,
    VIDEOSTATUS_PLAYING_OGV,
    VIDEOSTATUS_PLAYING_RSV,
};

int currentVideoFrame = 0;
int videoFrameCount   = 0;
int videoWidth        = 0;
int videoHeight       = 0;
float videoAR         = 0;

THEORAPLAY_Decoder *videoDecoder;
const THEORAPLAY_VideoFrame *videoVidData;
THEORAPLAY_Io callbacks;

byte videoSurface = 0;
int videoFilePos  = 0;
int videoPlaying  = 0;
int vidBaseticks  = 0;

bool videoSkipped = false;

#if RETRO_USE_FFMPEG
static FFmpegVideoFrame ffmpegCurrentFrame;
static bool ffmpegHasCurrentFrame = false;

static int ffmpegRead(void *userdata, uint8_t *buffer, int bufferSize)
{
    FileIO *file = static_cast<FileIO *>(userdata);
    return static_cast<int>(fRead(buffer, 1, bufferSize, file));
}

static int64_t ffmpegSeek(void *userdata, int64_t offset, int whence)
{
    FileIO *file = static_cast<FileIO *>(userdata);
    if (whence & AVSEEK_SIZE) {
        const int64_t current = fTell(file);
        if (fSeek(file, 0, SEEK_END) < 0)
            return -1;
        const int64_t size = fTell(file);
        fSeek(file, current, SEEK_SET);
        return size;
    }

    return fSeek(file, offset, whence & ~AVSEEK_FORCE);
}

static void ffmpegClose(void *userdata)
{
    fClose(static_cast<FileIO *>(userdata));
}
#endif

static long videoRead(THEORAPLAY_Io *io, void *buf, long buflen)
{
    FileIO *file    = (FileIO *)io->userdata;
    const size_t br = fRead(buf, 1, buflen * sizeof(byte), file);
    if (br == 0)
        return -1;
    return (int)br;
} // IoFopenRead

static void videoClose(THEORAPLAY_Io *io)
{
    FileIO *file = (FileIO *)io->userdata;
    fClose(file);
}

void PlayVideoFile(char *filePath, int audioTrack, const char *videoType)
{
    std::string videoName(filePath);
    if (videoName.size() >= 2 && StrComp(videoName.c_str() + videoName.size() - 2, "us"))
        videoName.resize(videoName.size() - 2);

    std::string selectedExtension = videoType ? videoType : "";
    if (!selectedExtension.empty() && selectedExtension[0] != '.')
        selectedExtension.insert(selectedExtension.begin(), '.');
    for (char &character : selectedExtension)
        character = static_cast<char>(tolower(static_cast<unsigned char>(character)));

    if (selectedExtension != ".ogv" && selectedExtension != ".mp4" && selectedExtension != ".mov" && selectedExtension != ".m4v") {
        PrintLog("Unsupported video type '%s'. Use ogv, mp4, mov, or m4v.", videoType ? videoType : "");
        return;
    }

    const size_t extensionPos = videoName.find_last_of('.');
    const size_t slashPos     = videoName.find_last_of("/\\");
    const bool hasExtension   = extensionPos != std::string::npos && (slashPos == std::string::npos || extensionPos > slashPos);
    if (hasExtension) {
        std::string fileExtension = videoName.substr(extensionPos);
        for (char &character : fileExtension)
            character = static_cast<char>(tolower(static_cast<unsigned char>(character)));
        if (fileExtension != selectedExtension) {
            PrintLog("Video file extension '%s' does not match the requested type '%s'.", fileExtension.c_str(), selectedExtension.c_str());
            return;
        }
    }
    else
        videoName += selectedExtension;

    FileIO *file = nullptr;
    char filepath[0x100] = {};
    std::string pathBuffer = "Data/Videos/" + videoName;
    std::string pathLower  = pathBuffer;
    for (char &character : pathLower)
        character = static_cast<char>(tolower(static_cast<unsigned char>(character)));

    bool addPath = true;
#if RETRO_USE_MOD_LOADER
    std::string modPath;
    for (int m = 0; m < modList.size(); ++m) {
        if (modList[m].active) {
            std::map<std::string, std::string>::const_iterator iter = modList[m].fileMap.find(pathLower);
            if (iter != modList[m].fileMap.cend()) {
                modPath = iter->second;
                addPath = false;
                break;
            }
        }
    }
#endif

    if (addPath) {
#if RETRO_PLATFORM == RETRO_UWP
        static char resourcePath[256] = { 0 };

        if (strlen(resourcePath) == 0) {
            auto folder = winrt::Windows::Storage::ApplicationData::Current().LocalFolder();
            auto path   = to_string(folder.Path());

            std::copy(path.begin(), path.end(), resourcePath);
        }

        snprintf(filepath, sizeof(filepath), "%s/%s", resourcePath, pathBuffer.c_str());
#elif RETRO_PLATFORM == RETRO_OSX || RETRO_PLATFORM == RETRO_ANDROID
        snprintf(filepath, sizeof(filepath), "%s/%s", gamePath, pathBuffer.c_str());
#else
        snprintf(filepath, sizeof(filepath), "%s%s", BASE_PATH, pathBuffer.c_str());
#endif
    }
    else
        snprintf(filepath, sizeof(filepath), "%s", modPath.c_str());

    file = fOpen(filepath, "rb");

    if (!file) {
        PrintLog("Couldn't find video file for '%s'!", filePath);
        return;
    }
    if (!addPath)
        Engine.usingDataFile = false;

    PrintLog("Loaded File '%s'!", filepath);

    if (selectedExtension == ".ogv") {
        callbacks.read     = videoRead;
        callbacks.close    = videoClose;
        callbacks.userdata = (void *)file;
        videoDecoder       = nullptr;
        videoVidData       = nullptr;
#if RETRO_USING_SDL2 && !RETRO_USING_OPENGL
        videoDecoder = THEORAPLAY_startDecode(&callbacks, /*FPS*/ 30, THEORAPLAY_VIDFMT_RGBA, audioTrack);
#endif

#if RETRO_USING_SDL1 && !RETRO_USING_OPENGL
        videoDecoder = THEORAPLAY_startDecode(&callbacks, /*FPS*/ 30, THEORAPLAY_VIDFMT_RGBA, audioTrack);
#endif

#if RETRO_USING_OPENGL
        videoDecoder = THEORAPLAY_startDecode(&callbacks, /*FPS*/ 30, THEORAPLAY_VIDFMT_RGBA, audioTrack);
#endif

        if (!videoDecoder) {
            PrintLog("Video Decoder Error!");
            return;
        }
        while (!videoVidData && THEORAPLAY_isDecoding(videoDecoder)) {
            videoVidData = THEORAPLAY_getVideo(videoDecoder);
            if (!videoVidData)
                SDL_Delay(1);
        }
        if (!videoVidData) {
            PrintLog("Video Error!");
            THEORAPLAY_stopDecode(videoDecoder);
            videoDecoder = nullptr;
            return;
        }
    }
    else {
#if RETRO_USE_FFMPEG
        if (!StartFFmpegVideo(file, ffmpegRead, ffmpegSeek, ffmpegClose, static_cast<unsigned int>(audioTrack))) {
            PrintLog("FFmpeg could not decode '%s'.", filepath);
            return;
        }

        ffmpegHasCurrentFrame = false;
        while (!GetFFmpegVideoFrame(ffmpegCurrentFrame) && IsFFmpegVideoDecoding())
            SDL_Delay(1);

        if (ffmpegCurrentFrame.pixels.empty()) {
            PrintLog("Video contains no decodable frames: '%s'.", filepath);
            StopFFmpegVideo();
            return;
        }
        ffmpegHasCurrentFrame = true;
#else
        fClose(file);
        PrintLog("MP4/MOV/M4V playback requires an FFmpeg-enabled build.");
        return;
#endif
    }

#if RETRO_USE_FFMPEG
    if (IsFFmpegVideoActive()) {
        videoWidth  = ffmpegCurrentFrame.width;
        videoHeight = ffmpegCurrentFrame.height;
    }
    else
#endif
    {
        videoWidth  = videoVidData->width;
        videoHeight = videoVidData->height;
    }
    videoAR = float(videoWidth) / float(videoHeight);

    SetupVideoBuffer(videoWidth, videoHeight);
    vidBaseticks = SDL_GetTicks();
    LockAudioDevice();
    ResetVideoAudioClock();
    videoPlaying = VIDEOSTATUS_PLAYING_OGV;
    trackID      = TRACK_COUNT - 1;
    UnlockAudioDevice();

    videoSkipped    = false;
    Engine.gameMode = ENGINE_VIDEOWAIT;
}

void UpdateVideoFrame()
{
    if (videoPlaying == VIDEOSTATUS_PLAYING_RSV) {
        if (currentVideoFrame < videoFrameCount) {
            GFXSurface *surface = &gfxSurface[videoSurface];
            byte fileBuffer     = 0;
            ushort fileBuffer2  = 0;
            FileRead(&fileBuffer, 1);
            videoFilePos += fileBuffer;
            FileRead(&fileBuffer, 1);
            videoFilePos += fileBuffer << 8;
            FileRead(&fileBuffer, 1);
            videoFilePos += fileBuffer << 16;
            FileRead(&fileBuffer, 1);
            videoFilePos += fileBuffer << 24;

            byte clr[3];
            for (int i = 0; i < 0x80; ++i) {
                FileRead(&clr, 3);
                activePalette32[i].r = clr[0];
                activePalette32[i].g = clr[1];
                activePalette32[i].b = clr[2];
                activePalette[i]     = ((ushort)(clr[0] >> 3) << 11) | 32 * (clr[1] >> 2) | (clr[2] >> 3);
            }

            FileRead(&fileBuffer, 1);
            while (fileBuffer != ',') FileRead(&fileBuffer, 1); // gif image start identifier

            FileRead(&fileBuffer2, 2); // IMAGE LEFT
            FileRead(&fileBuffer2, 2); // IMAGE TOP
            FileRead(&fileBuffer2, 2); // IMAGE WIDTH
            FileRead(&fileBuffer2, 2); // IMAGE HEIGHT
            FileRead(&fileBuffer, 1);  // PaletteType
            bool interlaced = (fileBuffer & 0x40) >> 6;
            if (fileBuffer >> 7 == 1) {
                int c = 0x80;
                do {
                    ++c;
                    FileRead(&fileBuffer, 1);
                    FileRead(&fileBuffer, 1);
                    FileRead(&fileBuffer, 1);
                } while (c != 0x100);
            }
            ReadGifPictureData(surface->width, surface->height, interlaced, graphicData, surface->dataPosition);

            SetFilePosition(videoFilePos);
            ++currentVideoFrame;
        }
        else {
            videoPlaying = VIDEOSTATUS_NOTPLAYING;
            CloseFile();
        }
    }
}

static void UpdateVideoTexture(const uint8_t *pixels, int width, int height)
{
#if RETRO_USING_OPENGL
    glBindTexture(GL_TEXTURE_2D, videoBuffer);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glBindTexture(GL_TEXTURE_2D, 0);
#elif RETRO_USING_SDL2
    SDL_UpdateTexture(Engine.videoBuffer, NULL, pixels, width * 4);
#elif RETRO_USING_SDL1
    SDL_LockSurface(Engine.videoBuffer);
    for (int row = 0; row < height; ++row)
        memcpy(static_cast<byte *>(Engine.videoBuffer->pixels) + row * Engine.videoBuffer->pitch, pixels + row * width * 4, width * 4);
    SDL_UnlockSurface(Engine.videoBuffer);
#endif
}

int ProcessVideo()
{
    if (videoPlaying == VIDEOSTATUS_PLAYING_OGV) {
        CheckKeyPress(keyPress);

        if (videoSkipped && fadeMode < 0xFF) {
            fadeMode += 8;
        }

        if (inputDevice[0][INPUT_BUTTONA].press || inputDevice[0][INPUT_START].press > 0) {
            if (!videoSkipped)
                fadeMode = 0;

            videoSkipped = true;
        }

#if RETRO_PLATFORM == RETRO_ANDROID
        if (touches > 0) {
            if (!videoSkipped)
                fadeMode = 0;

            videoSkipped = true;
        }
#endif

        if (fadeMode <= 0) {
            PlaySfxByName("Menu Decide", false);
        }

        if (videoSkipped && fadeMode >= 0xFF) {
            return QuitVideo();
        }

        // Don't pause or it'll go wild
        if (videoPlaying == VIDEOSTATUS_PLAYING_OGV) {
            Uint32 now = SDL_GetTicks() - (Uint32)vidBaseticks;

#if RETRO_USE_FFMPEG
            if (IsFFmpegVideoActive()) {
                if (HasFFmpegVideoAudio() && audioEnabled) {
                    const uint64_t audioClockMs = GetVideoAudioClockMs();
                    if (audioClockMs > 0)
                        now = static_cast<Uint32>(audioClockMs);
                }

                if (!ffmpegHasCurrentFrame) {
                    if (!GetFFmpegVideoFrame(ffmpegCurrentFrame)) {
                        if (!IsFFmpegVideoDecoding())
                            return QuitVideo();
                        return VIDEOSTATUS_PLAYING_RSV;
                    }
                    ffmpegHasCurrentFrame = true;
                }

                if (ffmpegCurrentFrame.playms > now)
                    return VIDEOSTATUS_PLAYING_RSV;

                FFmpegVideoFrame frame = std::move(ffmpegCurrentFrame);
                ffmpegHasCurrentFrame  = false;
                FFmpegVideoFrame next;
                while (GetFFmpegVideoFrame(next)) {
                    if (next.playms > now) {
                        ffmpegCurrentFrame    = std::move(next);
                        ffmpegHasCurrentFrame = true;
                        break;
                    }
                    frame = std::move(next);
                }

                UpdateVideoTexture(frame.pixels.data(), frame.width, frame.height);
                return VIDEOSTATUS_PLAYING_RSV;
            }
#endif

            if (!videoVidData) {
                videoVidData = THEORAPLAY_getVideo(videoDecoder);
                if (!videoVidData) {
                    if (!THEORAPLAY_isDecoding(videoDecoder))
                        return QuitVideo();
                    return VIDEOSTATUS_PLAYING_RSV;
                }
            }

            if (videoVidData->playms > now)
                return VIDEOSTATUS_PLAYING_RSV;

            const THEORAPLAY_VideoFrame *frame = videoVidData;
            videoVidData                         = NULL;
            const THEORAPLAY_VideoFrame *next;
            while ((next = THEORAPLAY_getVideo(videoDecoder)) != NULL) {
                if (next->playms > now) {
                    videoVidData = next;
                    break;
                }

                THEORAPLAY_freeVideo(frame);
                frame = next;
            }

            UpdateVideoTexture(frame->pixels, frame->width, frame->height);

            THEORAPLAY_freeVideo(frame);

            return VIDEOSTATUS_PLAYING_RSV; // its playing as expected
        }
    }

    return VIDEOSTATUS_NOTPLAYING; // its not even initialised
}

int QuitVideo()
{
    StopVideoPlayback();
    ResumeSound();
    return VIDEOSTATUS_PLAYING_OGV; // video finished
}

void StopVideoPlayback()
{
    if (videoPlaying == VIDEOSTATUS_PLAYING_OGV) {
        // `videoPlaying` and `videoDecoder` are read by
        // the audio thread, so lock it to prevent a race
        // condition that results in invalid memory accesses.
        LockAudioDevice();

#if RETRO_USE_FFMPEG
        if (IsFFmpegVideoActive()) {
            StopFFmpegVideo();
            ffmpegCurrentFrame      = {};
            ffmpegHasCurrentFrame = false;
        }
#endif

        if (videoSkipped && fadeMode >= 0xFF)
            fadeMode = 0;

        if (videoVidData) {
            THEORAPLAY_freeVideo(videoVidData);
            videoVidData = NULL;
        }
        if (videoDecoder) {
            THEORAPLAY_stopDecode(videoDecoder);
            videoDecoder = NULL;
        }

        CloseVideoBuffer();
        videoPlaying = VIDEOSTATUS_NOTPLAYING;

        UnlockAudioDevice();
    }
}

void SetupVideoBuffer(int width, int height)
{
#if RETRO_USING_OPENGL
    if (videoBuffer > 0) {
        glDeleteTextures(1, &videoBuffer);
        videoBuffer = 0;
    }
    glGenTextures(1, &videoBuffer);
    glBindTexture(GL_TEXTURE_2D, videoBuffer);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    if (!videoBuffer)
        PrintLog("Failed to create video buffer!");
#elif RETRO_USING_SDL1
    Engine.videoBuffer = SDL_CreateRGBSurface(0, width, height, 32, 0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);

    if (!Engine.videoBuffer)
        PrintLog("Failed to create video buffer!");
#elif RETRO_USING_SDL2
    Engine.videoBuffer = SDL_CreateTexture(Engine.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, width, height);

    if (!Engine.videoBuffer)
        PrintLog("Failed to create video buffer!");
#endif

    InitVideoBuffer(width, height);
}

void InitVideoBuffer(int width, int height)
{
#if !RETRO_USING_OPENGL && RETRO_SOFTWARE_RENDER
    if (Engine.videoBuffer) {
#if RETRO_USING_SDL2
        auto pixels = std::vector<byte>(static_cast<size_t>(width) * height * 4, 0);
        SDL_UpdateTexture(Engine.videoBuffer, NULL, pixels.data(), width * 4);
#elif RETRO_USING_SDL1
        SDL_FillRect(Engine.videoBuffer, NULL, SDL_MapRGBA(Engine.videoBuffer->format, 0, 0, 0, 255));
#endif
    }
#endif
}

void CloseVideoBuffer()
{
    if (videoPlaying == VIDEOSTATUS_PLAYING_OGV) {
#if RETRO_USING_OPENGL
        if (videoBuffer > 0) {
            glDeleteTextures(1, &videoBuffer);
            videoBuffer = 0;
        }
#elif RETRO_USING_SDL1
        SDL_FreeSurface(Engine.videoBuffer);
        Engine.videoBuffer = nullptr;
#elif RETRO_USING_SDL2
        SDL_DestroyTexture(Engine.videoBuffer);
        Engine.videoBuffer = nullptr;
#endif
    }
}
