![](logo.png?raw=true)

A complete decompilation of Retro Engine v4 and the menus from Sonic 1 and 2 (2013).

This project is a fork of RSDKv4+, which was used to update the mobile remakes of Sonic 1 and 2 (2013) and aims to improve many already existing functions and add a big variety of new ones.

# **LIST OF THE NEW FEATURES & CHANGES (A MORE DETAILED CHANGELOG WILL BE PROVIDED SOON)** //Variables kept for legacy mods.
 * SteamAPI has been implemented. If you own Sonic Origins on Steam, Origins features will be enabled and if you own Sonic Origins Plus you can play as Amy! (can be toggled, see [here](#compiling))
  * Custom Discord RPC has been added (I'll probably make a guide on how it works, no promises though.) You'll have to make your own [Discord Application](https://discord.com/developers/applications) and add your own art. For the images, links also works. The new functions include:
    * SetPresenceState("yourtexthere")
    * SetPresenceDetails("yourtexthere")
    * SetPresenceLargeImage("yourimagenamehere", isLink) - Text has to be the same name as the asset, the *false* or *true* determines if the image is a link or not.
    * SetPresenceLargeText("yourtexthere")
    * SetPresenceSmallImage("yourimagenamehere", isLink) - Text has to be the same name as the asset, the *false* or *true* determines if the image is a link or not.
    * SetPresenceSmallText("yourtexthere")
    * UpdatePresence() - Sends over the updates to Discord.
    * ClearPresence() - Clears everything from your current activity.
    * ClearPresenceType() - Clears a specific type of activity.
 * Video Player has been ported over from CD, allowing videos in `.ogv`, `.mp4`, `.mov`, and `.m4v` to be played from `Data/Videos`. `LoadVideo(video, audioTrack, type)` requires `type` to be one of `"ogv"`, `"mp4"`, `"mov"`, or `"m4v"`. Video types other than ogv have problems, recommended to use ogv
 * Compatibility with mods / projects that run on the older syntax.
 * Many original limitations have been hugely buffed (e.g. more chunks, tiles, and objects can be in a stage, music file size can be larger, etc)
 * Objects that use animation files (e.g. players) now support ink effects.
 * New username feature, if you have Steam enabled it'll automatically use your Steam username on first launch. Otherwise, it can be set from the settings.ini.
 * Online multiplay!
 * New functions:
    * PauseSfx(SfxName) - Pauses the defined SFX.
    * ResumeSFX(SfxName) - Resumes the defined SFX.
    * SetClassicFade(r, g, b, alpha) - Works exactly like SetScreenFade but the fading itself is more like the Classics.
    * CheckUpdates("GitHubPageLink") - Checks whether your game needs an update.
    * LoadWebsite("WebsiteLink") - Opens up any web link into your browser (please don't abuse this...)
    * VibrateController(controllerID, intensity, timer) - Determines whether or not the controller should vibrate.
    * SetControllerLEDColour(controllerID, r, g, b) - (PLAYSTATION CONTROLLERS ONLY) Changes the colour of the LED on a controller.
    * CheckAnyButtonPressed() - Stores any button you've just pressed, whether on keyboard or controller (recorded in SDL2 keycodes.)
    * CheckControllerConnect() - Checks whether a controller has been connected.
    * CheckControllerDisconnect() - Checks whether a controller has been disconnected.
    * CheckMouseMoved() - Checks whether the cursor has been moved anytime.
    * CheckMouseLeftPress() - Checks whether the left mouse button has been pressed.
    * CheckMouseRightPress() - Checks whether the right mouse button has been pressed.
    * GetPlaytimeHours() - Gets the playtime in hours.
    * GetPlaytimeMinutes() - Gets the playtime in minutes.
    * GetPlaytimeSeconds() - Gets the playtime in seconds.
    * GetUsername(textMenu) - Grabs the username from the settings.ini.
    * SetUsername("NewName") - Sets the username and saves it into the settings.ini.
    * LoadSpriteAnimation2(path, scope) - Loads an additional sprite animation file with global or stage lifetime.
    * CreateSpriteAnimation(identifier, frameCount, listCount, scope) - Reserves a script-created sprite animation.
    * SetSpriteAnimation(aniFrames, listID, animator, forceApply, frameID) - Sets an entity's animation from a sprite animation file.
    * FileHandle(name, type, line, Line, Column, store) - Reads or edits a text file beneath the game executable's folder.
  * New variables:
    * "engine.platformID" - Restored back into v4 and stores the platform you're currently playing on.
    * "temp8"
    * "temp9"
    * "temp10"
    * "menu3.selection"
    * "menu4.selection"
    * "key.pressed[SDL_SCANCODE]" - Checks if a certain key is pressed, refer to [here](https://wiki.libsdl.org/SDL2/SDLScancodeLookup) to check the value of a specific scancode.
    * "key.down[SDL_SCANCODE]" - Same as above, but this time it's held down.
    * "controller.pressed[BUTTON_ID]" - Checks if a certain controller button is pressed, refer to [here](https://rsdkmodding.com/RSDKv4/Decompilation/SettingsINI/#controller-buttons) to check the value of a specific button.
    * "controller.down[BUTTON_ID]" - Same as above, but this time it's held down.
    * "game.checkForUpdates" - Links with CheckUpdates in the settings.ini, and allows for update checking.
    * "game.networkPing" - Returns the amount of time it takes to update when using network features.
    * "controller.device" - Returns the current controller type, refer to [Script.cpp](https://github.com/prodnw/rsdkv4-plus/blob/b58adf5d3620afe3d373273660a7b282ca1ddbae/RSDKv4/Script.cpp#L4627-L4628) for what each value means.
    * "controller.wired" - Returns whether your controller is being used through a wire or not.
    * "controller.vibrationEnabled" - Links with ControllerVibration in the settings.ini, and allows a controller to vibrate.
    * "tempStr0/1/2/3/4/5/6/7/8/9/10" - Temporary values that hold text.
    * "system.timeYear" - Grabs the year value from your system clock.
    * "system.timeMonth" - Grabs the month value from your system clock.
    * "system.timeDay" - Grabs the day value from your system clock.
    * "system.timeHour" - Grabs the hour value from your system clock.
    * "system.timeMinute" - Grabs the minute value from your system clock.
    * "system.timeSecond" - Grabs the seconds value from your system clock.
    * "discord.enableRPC" - (DISCORD SDK MUST BE INSTALLED AND TURNED ON) Enables or disables the use of Discord RPC in the settings.ini.
    * "gamepad.batteryLevel" - The status of your gamepad battery level.
    * "engine.windowFocused" - Checks whether the window is focussed or not.
    * "engine.usernameLength" - Grabs the value of the length of the username you set in settings.ini.

  * New aliases:
    * "SCOPE_GLOBAL" - Keeps a sprite animation loaded across stage changes when used by LoadSpriteAnimation2.
    * "SCOPE_STAGE" - Clears a sprite animation with stage assets when used by LoadSpriteAnimation2.
    * "FX_HSCALE" - Horizontal scaling of a sprite.
    * "FX_VSCALE" - Vertical scaling of a sprite.
    * "FX_ALL" - New FX command for DrawSpriteFX, and allows for every effect to be used at once.
    * "MENU_3"
    * "MENU_4"
    * "RETRO_WIN" - Used for engine.platformID
    * "RETRO_OSX" - Used for engine.platformID
    * "RETRO_XBOX_360" - Used for engine.platformID
    * "RETRO_PS3" - Used for engine.platformID
    * "RETRO_iOS" - Used for engine.platformID
    * "RETRO_ANDROID" - Used for engine.platformID
    * "RETRO_WP7" - Used for engine.platformID
    * "RETRO_UWP" - Used for engine.platformID
    * "RETRO_LINUX" - Used for engine.platformID
    * "RETRO_SWITCH" - Used for engine.platformID
  * New native functions (used via "CallNativeFunction"/"2"/"4" - be sure to add these as values in GameConfig.bin/Game.xml!)
    * GetModID("ModName") - Gets the ID of any mod in in the mod list via name and stores it in the checkResult (this could be used for checking if another mod is enabled, allowing for improved compatibility.)
    * GetModAuthorURL() - Gets the the AuthorURL from a certain mod and stores it in a text menu.
  * ModAPI Adjustments
    * "AuthorURL" - Add a URL to one of your social media pages, whatever it could be. Can pair well with LoadWebsite to open from in the engine.
  * PLEASE MESSAGE ME ON DISCORD IF YOU ARE HAVING ANY TROUBLE WITH GETTING THESE FUNCTIONS WORKING - MY USERNAME IS the_annoying_fox.

## RSDKv3 data compatibility

The RSDKv4 engine loads RSDKv3 `.rsdk` archives through compatibility adapters for archive access, GameConfig, stage configuration, Act layouts, background layers, and bytecode. V3 opcodes and legacy operand layouts are adapted to the v4 script engine; the project does not include or dispatch to a separate RSDKv3 runtime.

Initial compatibility has been smoke-tested with `SonicCD.rsdk`, including title startup and R11A Act 1 asset loading and object-script initialization. `ObjectPlayerInteraction` events and `PlayerObjectCollision` calls are routed through the existing script engine; full gameplay and multiplayer interaction remain under validation.

## Embedded GIF palettes

Mods can add `UseEmbeddedGIFPalettes=true` to their root `mod.ini` to render GIF sprite sheets and stage tile art with each GIF's embedded color table instead of the active player or level palette. This is disabled by default. When enabled by any active mod, it applies to GIF art across the active mod stack, so palette cycling and recoloring do not affect those images.

## Script variables // feel like removing this. Unless someone proves me of it's use.

Declare mutable variables at the top level of an RSDK script, before its events or functions. Their names are available throughout the compiled scripts; use each name only once.

The initializer determines the variable type:

```text
rsdk lives = 3
rsdk greeting = "hello"
rsdk speed = 1.5f
rsdk preciseSpeed = 1.234567890123d
rsdk startingSpeed = speed
```

An integer literal creates an integer variable, a quoted literal creates a string variable, and numeric literals with an `f` or `d` suffix create a 32-bit float or 64-bit double. Initializing from another declared variable copies its initial value and type.

Variables can be updated in event and function bodies. Float and double values support arithmetic (`+`, `-`, `*`, `/`, `%`), increment/decrement, sign changes, and comparisons, including `if` and `while` conditions. Operations with a float or double operand use floating-point math; assigning the result to an integer variable truncates the fractional part. Bitwise and shift operators, and existing engine functions that take integer parameters, continue to use integer values.

```text
eventObjectUpdate
    speed += 0.25f
    if speed > 2.0f
        greeting = "fast"
    end if
endevent
```

## LoadSpriteAnimation2 // might remove this as proven useless.

`LoadSpriteAnimation2(path, scope)` loads an animation file from `Data/Sprites/` and assigns it to the current object script. `path` is relative to that directory. Use `SCOPE_GLOBAL` to keep the animation loaded across stage changes, or `SCOPE_STAGE` to clear it with stage assets. The function places the loaded animation ID in `checkResult`, or `-1` if loading fails.

```text
LoadSpriteAnimation2("Test/MyAnim.ani", SCOPE_STAGE)
temp0 = checkResult
```

`.ani` and `.bin` filenames are accepted when the file contains animation data in the RSDKv4 animation format.

## CreateSpriteAnimation

`CreateSpriteAnimation(identifier, frameCount, listCount, scope)` reserves an in-memory animation file from the engine's shared animation pools. `identifier` is unique; `frameCount` and `listCount` are positive frame and animation-entry capacities. Use `SCOPE_GLOBAL` to preserve the reservation across stage changes, or `SCOPE_STAGE` to clear it with stage assets.

The function writes the animation-file ID to `checkResult`, or `-1` if creation fails. Repeating the call with the same identifier and settings returns the existing ID; reusing an identifier with different settings fails.

```text
CreateSpriteAnimation("Test/MyAnim.bin", 256, 32, SCOPE_STAGE)
temp0 = checkResult
```

## SetSpriteAnimation

`SetSpriteAnimation(aniFrames, listID, animator, forceApply, frameID)` applies an animation list and starting frame to an entity. `aniFrames` is the animation-file ID returned by `LoadSpriteAnimation2` or `CreateSpriteAnimation` (valid IDs are 0-1023), and `listID` selects an animation in that file. `animator` is an index in the entity list, such as `object.entityPos`; it is not an animator pointer. `frameID` is the initial frame.

If `forceApply` is false, selecting the entity's current animation file and list does not restart playback; if true, the animation is reset to `frameID`. An invalid animation-file ID clears the entity's animation override, while an invalid list or frame leaves the entity unchanged.

```text
SetSpriteAnimation(temp0, 0, object.entityPos, true, 0)
```

## FileHandle

`FileHandle(name, type, line, Line, Column, store)` reads or edits a text file using a path relative to the game's executable folder. Paths must stay inside that folder and its subfolders; absolute paths and `..` path components are rejected. The target must be a text file no larger than 16 MiB (If you have a file that is larger than 16mb then you need to seperate it.). `checkResult` is true on success and false on invalid arguments, missing files, or I/O errors.

Line and column indexes are zero-based. `line` selects the source line; `Line` is the target line for `M` and `ML`; `Column` is the source character position for `M`. Unused numeric arguments can be set to `0`.

| `type` | Behavior |
| --- | --- |
| `"R"` | Reads line `line` into `store`. Use `line = -1` to read the whole file. For a read result, `store` must be a string variable such as `tempStr0`; the output is limited to 16,383 characters. |
| `"C"` | Creates an empty file. Fails if the file already exists. |
| `"A"` | Appends `store` to the end of the selected line without adding a newline. |
| `"RM"` | Clears the selected line's contents but keeps the line. |
| `"RE"` | Replaces the selected line with `store`. |
| `"AL"` | Adds `store` as a new final line. |
| `"RML"` | Removes the selected line entirely. |
| `"M"` | Moves the character at `Column` in source `line` to the end of target line `Line`. |
| `"ML"` | Moves source line `line` to final line index `Line`. |

`store` is the text to write for `"A"`, `"RE"`, and `"AL"`, or the output string variable for `"R"`. Pass `0`, `"-"`, or `"NULL"` when the operation does not need a value. For example:

```text
FileHandle("Data/Save/notes.txt", "C", 0, 0, 0, 0)
FileHandle("Data/Save/notes.txt", "AL", 0, 0, 0, "First line")
FileHandle("Data/Save/notes.txt", "A", 0, 0, 0, " (continued)")
FileHandle("Data/Save/notes.txt", "R", 0, 0, 0, tempStr0)
if checkResult == true
    Print(tempStr0)
end if
FileHandle("Data/Save/notes.txt", "ML", 0, 1, 0, 0)
```

`"RM"` clears a line's text; `"RML"` removes the line and shifts subsequent lines up. `"M"` and `"ML"` require both source and target lines to exist. The function edits plain text; it is not intended for binary files.

## Custom shaders

The desktop OpenGL renderer can load GLSL vertex/fragment shader pairs. Put the shader sources in the game's files (for example under `Data/Shaders/`) and call `LoadShader(vertexPath, fragmentPath)`. It returns a shader ID in `checkResult`, or `-1` if loading or compilation fails. Up to 64 shader pairs can be loaded. Custom shaders require the hardware OpenGL renderer and OpenGL 2.0 or newer; they are not available in the software renderer or on the current Android/Switch renderer paths.

Use `SetShader(shaderID)` before drawing to apply the shader to subsequently queued render states. Call `SetShader(-1)` to return to the fixed-function renderer. Render commands are queued, so set the shader before the draw calls it should affect.

```text
LoadShader("Data/Shaders/Example.vert", "Data/Shaders/Example.frag")
temp0 = checkResult
if temp0 >= 0
    SetShader(temp0)
    DrawSprite(0)
    SetShader(-1)
end if
```

For native C++ objects, use the same loader and `SetRenderShader(shaderID)` around render calls. The current renderer automatically assigns texture unit 0 to a fragment uniform named `uTexture`; other uniforms are not set automatically. These shaders use the compatibility-profile vertex inputs and built-ins, such as `gl_Vertex`, `gl_MultiTexCoord0`, and `gl_Color`.

Example pair:

```glsl
// Example.vert
#version 120
varying vec2 vUV;
varying vec4 vColor;
void main()
{
    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;
    vUV = gl_MultiTexCoord0.xy;
    vColor = gl_Color;
}
```

```glsl
// Example.frag
#version 120
uniform sampler2D uTexture;
varying vec2 vUV;
varying vec4 vColor;
void main()
{
    gl_FragColor = texture2D(uTexture, vUV) * vColor;
}
```

## Seamless scene transitions //Used for a different developmental version of RSDKU using rsdk runtimes MIGHT work on this version and useful for mania cd mods... Maybe.

Set `stage.activeList` and `stage.listPos` to the destination, then call `LoadScene()` for a no-fade transition. Unlike `LoadStage()`, it carries camera-targeted players' position, velocity, speed, state, direction, and object values into the destination.

`forceHardReset` defaults to `0`. If the destination uses the same stage folder, the engine reuses the loaded stage object scripts and skips the full asset reload while rebuilding the destination layout. Set `forceHardReset = 1` before `LoadScene()` to force a full asset reload; the flag resets after that reload. A different stage folder is always loaded normally.

```text
stage.activeList = 1
stage.listPos = 2
forceHardReset = 0
LoadScene()
```

## The link below is a link which leads to a fork of the RSDK Wiki, featuring documentation on v4+. If you wish to use this engine then please take a look at what we have to offer. Do note that it is still WIP and will be updated overtime.
https://prodnw.github.io/RSDK-Modding-Wiki-v4-Plus/

# Fork Credits
 * 

# **SUPPORT THE OFFICIAL RELEASE OF SONIC 1 & 2**
+ Without assets from the official releases, this decompilation will not run.

+ You can get official releases of Sonic 1 & Sonic 2 from:
  * Windows
    * Via Steam, from [Sonic Origins](https://store.steampowered.com/app/1794960)
    * Via the Epic Games Store, from [Sonic Origins](https://store.epicgames.com/en-US/p/sonic-origins)
  * Nintendo Switch, from [Sonic Origins on the eShop](https://www.nintendo.com/games/detail/sonic-origins-switch/)
  * iOS, Via the App Store
  * Android, Via Google Play or Amazon
    * Note that the mobile releases have been delisted. However, if you have downloaded one of these releases in the past, you can redownload it at any time in your device or store account's purchase history.

Even if your platform isn't supported by the official releases, you **must** buy or officially download it for the assets (you don't need to run the official release, you just need the game assets). See [here](https://rsdkmodding.com/Guides/Games/Sonic1-2/Datapack/) for a guide on how to find the required assets from your legally obtained copy/copies of the game(s).

If you want to transfer your save(s) from the official mobile version(s), the **Android pre-forever** file path is `Android/data/com.sega.sonic1 or 2/SGame.bin` (other versions may have different file paths). Copy that file as `SData.bin` into `%LOCALAPPDATA%\Sonic 1` or `%LOCALAPPDATA%\Sonic 2` on Windows, depending on the game. On other platforms, copy it into the decompilation's folder.

# Additional Tweaks
* Added the built in script compiler from RSDKv5U.
* Added a built in mod loader and API, allowing to easily create and play mods with features such as save file redirection, custom achievements and XML GameConfig data.
* [Custom menu and networking system for Sonic 2 multiplayer, allowing anyone to host and join servers and play 2P VS.](#server)
* Egg Gauntlet Zone is playable in the Time Attack menu in Sonic 2, if you're using a version of the game that includes it.
* There is now a `settings.ini` file that the game uses to load all settings, similar to Sonic Mania.
* The dev menu can now be accessed from anywhere by pressing the `ESC` key if enabled in the config.
* The `F12` pause, `F11` step over & fast forward debug features from Sonic Mania have all been ported and are enabled if `devMenu` is enabled in the config.
* A number of additional dev menu debug features have been added:
  * `F1` will load the first scene in the Presentation stage list (usually the title screen).
  * `F2` and `F3` will load the previous and next scene in the current stage list.
  * `F5` will reload the current scene, as well as all assets and scripts.
  * `F8` and `F9` will visualize touch screen and object hitboxes.
  * `F10` will activate a palette overlay that shows the game's 8 internal palettes in real time.
* Added the idle screen dimming feature from Sonic Mania Plus, as well as allowing the user to disable it or set how long it takes for the screen to dim.

# (WINDOWS) Note
To run the EXE files, you need to have the [C++ Redistribute](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist?view=msvc-170#latest-supported-redistributable-version) installed.

# How to Build

This repository contains source code and project tooling, not a complete game or commercial game assets. Building requires game data obtained from a copy you are authorized to use, and proprietary/private keys must never be added to the repository.

This project uses [CMake](https://cmake.org/), a versatile building system that supports many different compilers and platforms. You can download CMake [here](https://cmake.org/download/). **(Make sure to enable the feature to add CMake to the system PATH during the installation!)**

## Get the source code

**DO NOT** download the source code ZIP archive from GitHub, as they do not include the submodules required to build the decompilation.

Instead, you will need to clone the repository using Git, which you can get [here](https://git-scm.com/downloads).

Clone the repo **recursively**, using:
`git clone --recursive https://github.com/prodnw/rsdkv4-plus.git`

If you've already cloned the repo, run this command inside of the repository:
```git submodule update --init --recursive```

## Getting dependencies

### Windows
 To handle dependencies, you'll need to install [Visual Studio Community](https://visualstudio.microsoft.com/downloads/) (make sure to install the `Desktop development with C++` package during the installation) and [vcpkg](https://learn.microsoft.com/en-us/vcpkg/get_started/get-started?pivots=shell-cmd#1---set-up-vcpkg) (You only need to follow `1 - Set up vcpkg`).

After installing those, run the following in Command Prompt (make sure to replace `[vcpkg root]` with the path to the vcpkg installation!):
- `[vcpkg root]\vcpkg.exe install glew sdl2 libogg libtheora libvorbis --triplet=x64-windows-static` (If you're compiling a 32-bit build, replace `x64-windows-static` with `x86-windows-static`.)
- Add `curl` before ` --triplet=` to use cURL/the update checker.

Download and extract a shared FFmpeg build that includes headers, `.lib` files, and DLLs. Set `FFMPEG_ROOT` to its extracted directory when configuring CMake; the FFmpeg DLLs will be copied next to the executable after building.

Finally, follow the [compilation steps below](#compiling) using `-DCMAKE_TOOLCHAIN_FILE=[vcpkg root]/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static -DCMAKE_PREFIX_PATH=[vcpkg root]/installed/x64-windows-static/ -DFFMPEG_ROOT=[FFmpeg root]` as arguments for `cmake -B build`.
  - Make sure to replace each instance of `[vcpkg root]` with the path to the vcpkg installation!
  - If you're compiling a 32-bit build, replace each instance of `x64-windows-static` with `x86-windows-static`.

### Linux
Install the following dependencies: then follow the [compilation steps below](#compiling):
- **pacman (Arch):** `sudo pacman -S base-devel cmake glew sdl2 libogg libtheora libvorbis ffmpeg`
- **apt (Debian/Ubuntu):** `sudo apt install build-essential cmake libglew-dev libglfw3-dev libsdl2-dev libogg-dev libtheora-dev libvorbis-dev libavformat-dev libavcodec-dev libavutil-dev libswscale-dev libswresample-dev`
- **rpm (Fedora):** `sudo dnf install make gcc cmake glew-devel glfw-devel SDL2-devel libogg-devel libtheora-devel libvorbis-devel ffmpeg-devel zlib-devel`
- **apk (Alpine/PostmarketOS)** `sudo apk add build-base cmake glew-dev glfw-dev sdl2-dev libogg-dev libtheora-dev libvorbis-dev ffmpeg-dev`
- Your favorite package manager here, [make a pull request](https://github.com/RSDKModding/RSDKv4-Decompilation/fork)
- To use cURL/the update checker, you may have to run one of the following commands depending on your system;
  - **pacman (Arch):** `sudo pacman -S curl`
  - **apt (Debian/Ubuntu):** `sudo apt install libcurl4-openssl-dev`
  - **rpm (Fedora):** `sudo dnf install libcurl-devel`
#### TODO - apk
  - **apk (Alpine/PostmarketOS)** `sudo apk add `

### Android
Follow the android build instructions [here.](./dependencies/android/README.md)

## Compiling

Compiling is as simple as typing the following in the root repository directory:
```
cmake -B build
cmake --build build --config release
```

The resulting build will be located somewhere in `build/` depending on your system.

The following cmake arguments are available when compiling:
- Use these by adding `-D[flag-name]=[value]` to the end of the `cmake -B build` command. For example, to build with `RETRO_DISABLE_PLUS` set to on, add `-DRETRO_DISABLE_PLUS=on` to the command.

### RSDKv4 flags
- `RETRO_REVISION`: What revision to compile for. Takes an integer, defaults to `3` (Origins).
- `RETRO_DISABLE_PLUS`: Whether or not to disable the Plus DLC. Takes a boolean (on/off): build with `on` when compiling for distribution. Defaults to `on`.
- `RETRO_FORCE_CASE_INSENSITIVE`: Forces case insensivity when loading files. Takes a boolean, defaults to `off`.
- `RETRO_MOD_LOADER`: Enables or disables the mod loader. Takes a boolean, defaults to `on`.
- `RETRO_NETWORKING`: Enables or disables networking features used for Sonic 2's 2P VS mode. Takes a boolean, defaults to `on`.
- `RETRO_USE_HW_RENDER`: Enables the Hardware Renderer used by the main menu and touch controls UI. Takes a boolean, defaults to `on`.
- `RETRO_ORIGINAL_CODE`: Removes any custom code. *A playable game will not be built with this enabled.* Takes a boolean, defaults to `off`.
- `RETRO_SDL_VERSION`: *Only change this if you know what you're doing.* Switches between using SDL1 or SDL2. Takes an integer of either `1` or `2`, defaults to `2`.

### RSDKv4+ flags
- `RETRO_USE_STEAM`: Enables the use of the SteamAPI, which can detects if you own [Sonic Origins](https://store.steampowered.com/app/1794960/Sonic_Origins/) and enable features specific to Origins. It also detects if you own [Sonic Origins Plus](https://store.steampowered.com/app/2343200/Sonic_Origins__Plus_Expansion_Pack/) and enables those features as well.
  - Defaults to `off`, requires the [Steamworks SDK](https://partner.steamgames.com/downloads/list) extracted to `./dependencies/all/steamworks_sdk`.
- `RETRO_USE_DISCORD`: Toggles whether or not Discord RPC is enabled, defaults to `off`, requires the [Discord SDK](https://discord.com/developers/docs/developer-tools/game-sdk#getting-started) `sdk` folder extracted to `./dependencies/all/discord_game_sdk`.
- `RETRO_USE_CURL`: Adds support for cURL, which is used for accessing websites, defaults to `off`.
- `RETRO_UPDATE_CHECKER`: Adds support for the update checker, which is used for checking updates, defaults to `off`, forces `RETRO_USE_CURL` to be set to `on`.
- `RETRO_ACCEPT_OLD_SYNTAX`: Adds back aliases that were previously defined within the engine and not the script, allowing compatibility for mods that were made with the old syntax, defaults to `off`.
- `RETRO_ICON_NAME`: Sets the icon path relative to `RSDKv4` for the built executable, defaults to `Icons/PC/RSDKv4 Decomp Icon.ico`.
- `RETRO_VANILLA_LIKE`: Brings back the original limitations of RSDKv4, while keeping new the features, defaults to `off`.

## Unofficial Branches (Please note these are just for regular v4, not RSDKU.)
Follow the installation instructions in the readme of each branch.
* For the **PlayStation Vita**, go to [Xeeynamo's fork](https://github.com/xeeynamo/Sonic-1-2-2013-Decompilation).
* For the **Nintendo Switch**, go to [heyjoeway's fork](https://github.com/heyjoeway/Sonic-1-2-2013-Decompilation).
* For the **Nintendo 3DS**, go to [JeffRuLz's fork](https://github.com/JeffRuLz/Sonic-1-2-2013-Decompilation).
  * A New Nintendo 3DS is required for the games to run smoothly.
* To play it on the web using **Wasm**, go to [mattConn's fork](https://github.com/mattConn/Sonic-Decompilation-WASM).

Because these branches are unofficial, we can't provide support for them and they may not be up-to-date.

## Other Platforms
Currently the only supported platforms are the ones listed above, however the backend uses libogg, libvorbis & SDL2 to power it (as well as tinyxml2 for the mod API and asio for networking), so the codebase is very multiplatform.
If you're able to, you can clone this repo and port it to a platform not on the list.

# Script LAN multiplayer

Scripts can host or join a direct IPv4 LAN session:

* `LANHost(port, maxPlayers, serverName)` starts a session. The limit includes the host; the host's player ID is `1`. It sets `checkResult` to indicate whether hosting started.
* `LANFindServers(port)` broadcasts on the local network for five seconds and sets `checkResult` to indicate whether the search started. `LANGetServerCount(count)` and `LANGetServerInfo(index, address, name, port, players, maxPlayers)` retrieve the results; `LANGetServerInfo` sets `checkResult` to indicate whether the zero-based index exists.
* `LANJoinServer(address, port, playerName)` connects to a host by IPv4 address and sets `checkResult` to indicate whether the connection attempt started. Use `LANGetState(state)` to poll progress and `LANIsHost(isHost)` to check the local role.
* `LANGetPlayerCount(count)` and `LANGetPlayerInfo(index, playerID, name)` query the current session. Player indexes are zero-based; IDs are stable for the duration of a session.
* `LANSetMaxPlayers(maxPlayers)` changes the limit while hosting, as long as it is not below the current player count; it sets `checkResult` to indicate success. The configured limit is script-controlled and there is no separate fixed engine player cap.
* `LANSendMessage(channel, targetID, message)` sends a script-defined message and sets `checkResult` to indicate whether it was accepted. Target `0` broadcasts to the other players; a nonzero target sends to that player ID. `LANReceiveMessage(senderID, channel, message)` reads one queued message and sets `checkResult` to indicate whether one was available.
* `LANDisconnect()` leaves the session or closes a hosted session.

Connection states returned by `LANGetState` are `0` idle, `1` searching, `2` hosting, `3` connecting, `4` connected, and `5` error. Messages are single UDP datagrams with a maximum payload of 1,170 bytes; delivery and ordering are not guaranteed. Discovery uses IPv4 broadcast, so it is intended for a local network. Direct sessions are unencrypted and unauthenticated; do not expose their ports to untrusted networks. Allow the game through the host's firewall.

## Typical workflow

These functions provide a small transport for scripts; they do not automatically synchronize game state. Both players need to run compatible scripts and agree on message channels and payload formats. A typical session works like this:

1. One player calls `LANHost` once. The other player either uses `LANFindServers` to browse for a host or connects directly with `LANJoinServer`.
2. The joining player polls `LANGetState` each frame until it reports `4` (connected) or `5` (error). The host can also poll the state and query its player list.
3. While connected, each script checks `LANReceiveMessage` and handles the messages it understands. Use `LANSendMessage` to send updates. Since messages may be lost or arrive out of order, important state should be resent or acknowledged by your script.
4. Call `LANDisconnect` when leaving the session.

The functions with output parameters write results into the variables passed to them. For example, `LANGetState(state)` fills `state`, while `LANGetServerInfo(...)` fills each supplied output variable and sets `checkResult` to indicate whether the requested server was found.

## Example: Discover and list LAN servers

Start discovery once, then call `ShowLANServers` periodically (for example, once per frame while the server browser is open). Discovery runs for five seconds and updates the result list during that time. The zero-based list index can be passed to `LANGetServerInfo`; use the returned address and port to join a server.

```text
function StartServerSearch
    LANFindServers(7777)
    if checkResult == true
        Print("Searching for LAN servers...")
    else
        Print("Could not start server search")
    end if
end function

function ShowLANServers
    temp0 = 0
    LANGetServerCount(temp0)
    temp1 = 0
    while temp1 < temp0
        tempStr0 = ""
        tempStr1 = ""
        temp2 = 0
        temp3 = 0
        temp4 = 0
        LANGetServerInfo(temp1, tempStr0, tempStr1, temp2, temp3, temp4)
        if checkResult == true
            Print(temp1 + ": " + tempStr1 + " at " + tempStr0 + ":" + temp2)
            Print("Players: " + temp3 + "/" + temp4)
        end if
        temp1 += 1
    loop
end function

function JoinFirstServer
    temp0 = 0
    LANGetServerCount(temp0)
    if temp0 > 0
        tempStr0 = ""
        tempStr1 = ""
        temp2 = 0
        temp3 = 0
        temp4 = 0
        LANGetServerInfo(0, tempStr0, tempStr1, temp2, temp3, temp4)
        if checkResult == true
            LANJoinServer(tempStr0, temp2, "PlayerName")
            if checkResult == true
                Print("Connecting to " + tempStr1 + "...")
            else
                Print("Could not start connection")
            end if
        end if
    end if
end function
```

`LANJoinServer` returning true means the connection attempt started, not that it has completed. Check `LANGetState` on later frames to detect success or failure.

# Example: Simple LAN Log Broadcaster
// ========================
// LAN Log Example
// ========================

// Call this once when you want to start hosting
function StartLANHost
    LANHost(7777, 8, "Log Test Server")   // port, max players, server name
    if checkResult == true
        Print("Hosting started successfully")
    else
        Print("Failed to start host")
    end if
end function


// Call this once when you want to join a server
function JoinLANServer
    // Replace with the real IP of the host (or use discovery)
    LANJoinServer("192.168.1.50", 7777, "PlayerName")
    if checkResult == true
        Print("Join request sent...")
    else
        Print("Failed to send join request")
    end if
end function


// Call this every frame (in ObjectMain or similar)
function UpdateLANLog
    temp0 = 0
    LANGetState(temp0)

    switch temp0
    case 4  // Connected
        // ---- Receive and print every incoming log message ----
        while true
            temp1 = 0          // senderID
            temp2 = 0          // channel
            temp3 = ""         // message

            LANReceiveMessage(temp1, temp2, temp3)
            if checkResult == false
                break          // no more messages
            end if

            // Only process our log channel (channel 0)
            if temp2 == 0
                // Print on every device that receives it
                Print("LAN LOG from player " + temp1 + ": " + temp3)
            end if
        loop
        break

    case 5  // Error
        Print("LAN Error - disconnecting")
        LANDisconnect()
        break
    end switch
end function


// Call this whenever you want to send a log to EVERYONE
function SendLANLog
    // channel 0, target 0 = broadcast to all other players
    LANSendMessage(0, 0, "Hello from me! This is a test log.")
    
    if checkResult == true
        // Also print it locally so the sender sees it too
        Print("LAN LOG (local): Hello from me! This is a test log.")
    else
        Print("Failed to send log message")
    end if
end function

// keep in mind, this still requires more work than just a simple logger if you want interactive players. we will be adding more lan features in the future.
# Server
The multiplayer server requires Python 3.8 or later. You can download Python [here](https://www.python.org/downloads/).

Before opening the server, all players need to edit the decompilation's `settings.ini` file to set `Host` and `Port` in the `Network` category to your local IPv4 address and the target port number, respectively. If you don't know what your local IPv4 address is, look up how to find it online. If you don't know what port number to use, use `8000`.

To use the server, open your console/shell in the folder [Server.py](./Server/Server.py) is located in, then run the command `py -3 Server.py [host ip] [port] debug`. You should see a "starting" line in the console if the server starts. To get a room code, open the Multiplayer menu (in Sonic 2, this is done after selecting a character in the 2P VS menu), then choose Host. To close the server, press CTRL+C in the console window.

> [!WARNING]
> The server is more-so a proof-of-concept and is known to be very unstable. Don't expect reliable connects to opponents.

> [!NOTE]
> The C++ server found in the `Server` folder has been deprecated and no longer works. It has been kept in the repo for reference purposes.

# FAQ
You can find the FAQ [here](./FAQ.md).

# Special Thanks
* [st×tic](https://github.com/stxticOVFL) for helping me fix bugs, tweaking up my sometimes sloppy code and generally being really helpful and fun to work with on this project.
* [biscuitball425](https://github.com/biscuitball425): for creating the header logo along with similar assets.
* Everyone in the [Retro Engine Modding Server](https://dc.railgun.works/retroengine) for being supportive of me and for giving me a place to show off these things that I've found.

# Contact:
Join the [Retro Engine Modding Discord Server](https://dc.railgun.works/retroengine) for any extra questions you may need to know about the decompilation or modding it.

# For modders:
Add "UseEmbeddedGIFPalettes = true" if you automatically want your sprites to use the embedded gif palletes instead of manually adding them in .act files. Otherwise turn true into false when you want to use your mod's .act files.

Please report any issues
