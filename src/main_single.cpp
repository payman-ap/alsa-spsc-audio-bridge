#include "audio_recorder.hpp"
#include "audio_player.hpp"
#include "wav_writer.hpp"
#include "ring_buffer.hpp"

#include <iostream>
#include <vector>
#include <cstring>

int main() {

    const std::string device_rec = "plughw:CARD=Audio,DEV=0";
    const std::string device_play = "default";

    const unsigned int sample_rate_req = 48000;
    const int channels = 1;
    const int frames_per_buffer = 512;
    const double seconds = 1.0;

    AudioRecorder recorder(
        device_rec,
        sample_rate_req,
        channels,
        frames_per_buffer
    );

    AudioPlayer player(
        device_play,
        sample_rate_req,
        channels,
        frames_per_buffer
    );

player.initialize();

    if (!player.initialize()) {
        std::cerr << "Player init failed" << std::endl;
        return 1;
    }
    if (!recorder.initialize()) {
        std::cerr << "Recorder init failed" << std::endl;
        return 1;
    }

    const unsigned int sample_rate = recorder.getSampleRate();

    // const int total_frames  = sample_rate * seconds;           // in frames
    // const int total_samples = total_frames * channels;         // in samples
    const int total_frames = static_cast<int>(static_cast<double>(sample_rate) * seconds);

    std::vector<int16_t> recorded_audio;
    recorded_audio.reserve(static_cast<std::size_t>(total_frames) * channels); // reserve samples

    static constexpr std::size_t RING_CAP = 16;
    RingBuffer<std::vector<int16_t>, RING_CAP> ring;

    // Working chunk — captureFrames() will resize it to the negotiated period.
    std::vector<int16_t> chunk(static_cast<std::size_t>(frames_per_buffer) * channels);

    int captured_frames = 0;
    int dropped_periods = 0;   // ring-full events (shouldn't happen in practice)

    // PREFILL_PERIODS × 512 frames / 48000 Hz ≈ 85 ms of headroom.
    constexpr int PREFILL_PERIODS = 8;
    for (int i = 0; i < PREFILL_PERIODS && captured_frames < total_frames; ++i) {
        int frames_captured = 0;
        if (!recorder.captureFrames(chunk, frames_captured) || frames_captured <= 0) {
            --i;   // don't count failed reads toward the prefill quota
            continue;
        }
        const int to_copy   = std::min(frames_captured, total_frames - captured_frames);
        const int to_copy_s = to_copy * channels;
        chunk.resize(static_cast<std::size_t>(to_copy_s));
        recorded_audio.insert(recorded_audio.end(), chunk.begin(), chunk.end());
        ring.push(chunk);          // fill the ring; ignore full (can't happen here)
        captured_frames += to_copy;
    }

    while (captured_frames < total_frames) {
        int frames_captured = 0;

        if (!recorder.captureFrames(chunk, frames_captured) || frames_captured <= 0)
            continue;   // ALSA overrun recovery or spurious short read — retry

        const int remaining   = total_frames - captured_frames;
        const int to_copy     = std::min(frames_captured, remaining);
        const int to_copy_s   = to_copy * channels;

        // Trim chunk to what was actually captured (handles short reads).
        chunk.resize(static_cast<std::size_t>(to_copy_s));

        // Accumulate for WAV — done here so we never lose a captured frame
        // even if the ring is momentarily full.
        recorded_audio.insert(
            recorded_audio.end(),
            chunk.begin(),
            chunk.end());

        // Push into ring; if full (shouldn't happen single-threaded) drop and
        // count so the problem is visible in the summary.
        if (!ring.push(chunk)) {
            ++dropped_periods;
        }

        captured_frames += to_copy;

        while (auto maybe = ring.pop()) {
            const std::vector<int16_t>& period = *maybe;
            const int period_frames = static_cast<int>(period.size()) / channels;
            player.playFrames(period, period_frames);
        }
    }

    // ── Summary ───────────────────────────────────────────────────────────────
    if (dropped_periods > 0)
        std::cerr << "[warn] ring-full drops: " << dropped_periods << "\n";

    bool success = WavWriter::write(
        "recorded.wav",
        recorded_audio,
        sample_rate,
        channels
    );

    if (!success) {
        std::cerr << "WAV save failed" << std::endl;
        return 1;
    }

    std::cout << "Saved recorded.wav ("
              << recorded_audio.size() / channels << " frames)\n";

    return 0;
}

