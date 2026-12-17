#include "RetroEngine.hpp"

#if !RETRO_USE_ORIGINAL_CODE

#if RETRO_PLATFORM == RETRO_WIN
#include "Windows.h"
#endif

static bool EnableConsole()
{
#if RETRO_PLATFORM == RETRO_WIN
    if (!GetConsoleWindow() && !AllocConsole()) {
        MessageBoxA(NULL, "Failed to create the logging console.", "Retro Engine", MB_OK | MB_ICONERROR);
        return false;
    }

    ShowWindow(GetConsoleWindow(), SW_SHOW);

    FILE *consoleStream = NULL;
    if (freopen_s(&consoleStream, "CONIN$", "r", stdin) != 0 || freopen_s(&consoleStream, "CONOUT$", "w", stdout) != 0
        || freopen_s(&consoleStream, "CONOUT$", "w", stderr) != 0) {
        MessageBoxA(NULL, "Failed to connect standard output to the logging console.", "Retro Engine", MB_OK | MB_ICONERROR);
        return false;
    }
#endif

    Engine.consoleEnabled = true;
    printf("Retro Engine console logging enabled.\n");
    fflush(stdout);
    return true;
}

void parseArguments(int argc, char *argv[])
{
    for (int a = 0; a < argc; ++a) {
        const char *find = "";

        find = strstr(argv[a], "stage=");
        if (find) {
            int b = 0;
            int c = 6;
            while (find[c] && find[c] != ';') Engine.startSceneFolder[b++] = find[c++];
            Engine.startSceneFolder[b] = 0;
        }

        find = strstr(argv[a], "scene=");
        if (find) {
            int b = 0;
            int c = 6;
            while (find[c] && find[c] != ';') Engine.startSceneID[b++] = find[c++];
            Engine.startSceneID[b] = 0;
        }

        find = strstr(argv[a], "console=true");
        if (find) {
            engineDebugMode       = true;
            Engine.devMenu        = true;
            EnableConsole();
        }

        find = strstr(argv[a], "usingCWD=true");
        if (find) {
            usingCWD = true;
        }
    }
}
#endif

#if RETRO_PLATFORM == RETRO_SWITCH
#include <switch.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/errno.h>
#include <arpa/inet.h>
#include <unistd.h>

static int s_nxlinkSock = -1;

static void initNxLink()
{
    if (R_FAILED(socketInitializeDefault()))
        return;

    s_nxlinkSock = nxlinkStdio();
    if (s_nxlinkSock >= 0)
        printf("printf output now goes to nxlink server\n");
    else
        socketExit();
}
#endif

int main(int argc, char *argv[])
{
#if !RETRO_USE_ORIGINAL_CODE && RETRO_PLATFORM == RETRO_WIN
    EnableConsole();
#endif

#if RETRO_PLATFORM == RETRO_SWITCH
    initNxLink();
#endif

#if !RETRO_USE_ORIGINAL_CODE
    parseArguments(argc, argv);
#endif

    SDL_SetHint(SDL_HINT_WINRT_HANDLE_BACK_BUTTON, "1");
    Engine.Init();
    Engine.Run();

#if !RETRO_USE_ORIGINAL_CODE
    if (Engine.consoleEnabled) {
#if RETRO_PLATFORM == RETRO_WIN
        FreeConsole();
#endif //! RETRO_PLATFORM == RETRO_WIN
    }
#endif //! !RETRO_USE_ORIGINAL_CODE

#if RETRO_PLATFORM == RETRO_SWITCH
    socketExit();
#endif //! NXLINK

    return 0;
}

#if RETRO_PLATFORM == RETRO_UWP
int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) { return SDL_WinRTRunApp(main, NULL); }
#endif
