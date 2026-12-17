add_library(RetroEngine SHARED ${RETRO_FILES})

set(DEP_PATH android)
set(RETRO_SDL_VERSION 2)
set(RETRO_USE_HW_RENDER ON)
set(RETRO_USE_STEAM OFF)
set(RETRO_OUTPUT_NAME "RetroEngine")

set(COMPILE_OGG TRUE)
set(COMPILE_THEORA TRUE)
set(COMPILE_VORBIS TRUE)

if(NOT RETRO_VCPKG_ROOT)
    if(DEFINED ENV{VCPKG_ROOT})
        set(RETRO_VCPKG_ROOT "$ENV{VCPKG_ROOT}")
    else()
        message(FATAL_ERROR "Set RETRO_VCPKG_ROOT to a vcpkg installation containing Android FFmpeg packages.")
    endif()
endif()

if(ANDROID_ABI STREQUAL "arm64-v8a")
    set(RETRO_FFMPEG_TRIPLET arm64-android)
elseif(ANDROID_ABI STREQUAL "armeabi-v7a")
    set(RETRO_FFMPEG_TRIPLET arm-neon-android)
elseif(ANDROID_ABI STREQUAL "x86")
    set(RETRO_FFMPEG_TRIPLET x86-android)
elseif(ANDROID_ABI STREQUAL "x86_64")
    set(RETRO_FFMPEG_TRIPLET x64-android)
else()
    message(FATAL_ERROR "Unsupported Android ABI for FFmpeg: ${ANDROID_ABI}")
endif()

set(RETRO_FFMPEG_PREFIX "${RETRO_VCPKG_ROOT}/installed/${RETRO_FFMPEG_TRIPLET}")
set(CMAKE_PREFIX_PATH "${RETRO_FFMPEG_PREFIX};${CMAKE_PREFIX_PATH}")
set(CMAKE_MODULE_PATH "${RETRO_FFMPEG_PREFIX}/share/ffmpeg;${CMAKE_MODULE_PATH}")
find_package(FFMPEG REQUIRED)
target_include_directories(RetroEngine PRIVATE ${FFMPEG_INCLUDE_DIRS})
target_link_directories(RetroEngine PRIVATE ${FFMPEG_LIBRARY_DIRS})
target_link_libraries(RetroEngine ${FFMPEG_LIBRARIES})

set(OGG_FLAGS -ffast-math -fsigned-char -O2 -fPIC -DPIC -DBYTE_ORDER=LITTLE_ENDIAN -D_ARM_ASSEM_ -w)
set(THEORA_FLAGS -ffast-math -fsigned-char -O2 -fPIC -DPIC -DBYTE_ORDER=LITTLE_ENDIAN -D_ARM_ASSEM_ -w)
set(VORBIS_FLAGS -ffast-math -fsigned-char -O2 -fPIC -DPIC -DBYTE_ORDER=LITTLE_ENDIAN -D_ARM_ASSEM_ -w)

target_link_libraries(RetroEngine
    android
    EGL
    GLESv1_CM
    log
    z
    jnigraphics
    OpenSLES
    SDL2
)

target_link_options(RetroEngine PRIVATE -u GameActivity_onCreate)