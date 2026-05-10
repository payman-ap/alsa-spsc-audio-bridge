cmake_minimum_required(VERSION 3.10)

project(cpp_audio)

find_package(PkgConfig REQUIRED)

pkg_check_modules(ALSA REQUIRED alsa)

add_executable(audio_capture
    src/main_single.cpp
    src/audio_recorder.cpp
    src/audio_player.cpp
    src/wav_writer.cpp
)

target_include_directories(audio_capture PRIVATE
    include
    ${ALSA_INCLUDE_DIRS}
)

# -Wall -Wextra for warningns, -pedantic : standard compliance
target_compile_options(audio_capture PRIVATE
    -O0
    -g
    -Wall
    -Wextra
    -pedantic
    ${ALSA_CFLAGS_OTHER}
)

target_link_libraries(audio_capture
    ${ALSA_LIBRARIES}
)