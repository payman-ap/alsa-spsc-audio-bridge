#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// No in-class initializers — use a factory function instead
// __attribute__((packed)) eliminates any compiler padding
struct WAVHeader {
    char     riff[4];
    uint32_t overall_size;
    char     wave[4];
    char     fmt_chunk_marker[4];
    uint32_t length_of_fmt;
    uint16_t format_type;
    uint16_t channels;
    uint32_t sample_rate;
    uint32_t byterate;
    uint16_t block_align;
    uint16_t bits_per_sample;
    char     data_chunk_header[4];
    uint32_t data_size;
} __attribute__((packed));

// Always exactly 44 bytes — the WAV spec mandates this
static_assert(sizeof(WAVHeader) == 44, "WAVHeader must be exactly 44 bytes");

class WavWriter {
public:
    static bool write(
        const std::string& filename,
        const std::vector<int16_t>& audio_data,
        unsigned int sample_rate,
        int channels
    );
};