#include "wav_writer.hpp"
#include <fstream>
#include <cstring>

bool WavWriter::write(
    const std::string& filename,
    const std::vector<int16_t>& audio_data,
    unsigned int sample_rate,
    int channels
) {
    WAVHeader header;

    // Initialize all char arrays explicitly — no in-class initializers now
    std::memcpy(header.riff,             "RIFF", 4);
    std::memcpy(header.wave,             "WAVE", 4);
    std::memcpy(header.fmt_chunk_marker, "fmt ", 4);
    std::memcpy(header.data_chunk_header,"data", 4);

    header.length_of_fmt  = 16;
    header.format_type    = 1;  // PCM
    header.channels       = static_cast<uint16_t>(channels);
    header.sample_rate    = sample_rate;
    header.bits_per_sample= 16;
    header.byterate       = sample_rate * channels * 16 / 8;
    header.block_align    = static_cast<uint16_t>(channels * 16 / 8);
    header.data_size      = static_cast<uint32_t>(audio_data.size() * sizeof(int16_t));
    header.overall_size   = header.data_size + sizeof(WAVHeader) - 8;

    std::ofstream file(filename, std::ios::binary);
    if (!file.is_open()) return false;

    file.write(reinterpret_cast<const char*>(&header), sizeof(WAVHeader));
    file.write(reinterpret_cast<const char*>(audio_data.data()), header.data_size);
    // file.close(); // not needed, ofstream closes, RAII
    return file.good();
}