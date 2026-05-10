cmake_minimum_required(VERSION 3.10)

project(cpp_audio)

find_package(PkgConfig REQUIRED)
pkg_check_modules(ALSA REQUIRED alsa)

include_directories(
    include
    ${ALSA_INCLUDE_DIRS}
)

add_executable(audio_capture
    src/main.cpp
    src/audio_recorder.cpp
    src/wav_writer.cpp
)

target_compile_options(audio_capture PRIVATE
    -O2
    -g
)

target_link_libraries(audio_capture
    ${ALSA_LIBRARIES}
)