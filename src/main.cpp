#include "audio_recorder.hpp"
#include "audio_player.hpp"
#include "wav_writer.hpp"
#include "ring_buffer.hpp"
#include "capture_thread.hpp"
#include "playback_thread.hpp"
#include <iostream>
#include <vector>
#include <cstring>
#include <thread>           // std::this_thread::sleep_for
#include <chrono>           // std::chrono::seconds

int main() {

    const std::string device_rec = "plughw:CARD=Audio,DEV=0"; // "plughw:1,0";
    const std::string device_play = "default"; // "pulse" or "plughw:CARD=Device,DEV=0"; // "plughw:0,0";

    const unsigned int sample_rate_req = 48000;
    const int channels = 1;
    const int frames_per_buffer = 512;
    const double seconds = 10.0;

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

    unsigned int sample_rate = recorder.getSampleRate();

    // const int total_samples = total_frames * channels;         // in samples
    const int total_frames  = static_cast<int>(static_cast<double>(sample_rate) * seconds);

    // ── Shared lock-free ring buffer (SPSC: capture → playback) ──────────────
    // CAP = 64 slots; each slot is one ALSA period (~10 ms) → ~640 ms headroom.
    // Both thread wrappers use the same CAP constant so the type matches.
    RingBuffer<std::vector<int16_t>, CAPTURE_RING_CAP> ring;

    // ── Spin up the two dedicated audio threads ───────────────────────────────
    CaptureThread  capture_thread (recorder, ring, channels);
    PlaybackThread playback_thread(player,   ring, channels, total_frames);
    capture_thread .start();
    playback_thread.start();

    // ── Main thread: just wait for the session to finish ─────────────────────
    //
    // PlaybackThread exits its loop once it has consumed `total_frames` frames.
    // We join it first (it finishes naturally), then tell the capture thread to
    // stop and join it.  This ordering avoids a race where capture keeps pushing
    // into the ring after the consumer is gone.
    playback_thread.join();
    capture_thread.stop();
    capture_thread.join();

    // ── Diagnostic summary ────────────────────────────────────────────────────
    if (capture_thread.overruns() > 0)
        std::cerr << "[warn] capture overruns (ring-full drops): "
                  << capture_thread.overruns() << "\n";

    // ring_waits is scheduling jitter — only warn on real ALSA EPIPE events.
    // max_consecutive_waits > ~3 suggests the capture thread is genuinely starving.
    std::cout << "[info] ring-empty waits (jitter, not glitches): "
              << playback_thread.ringWaits() << "\n"
              << "  (max consecutive: " << playback_thread.maxConsecutiveWaits() << ")\n";
    if (playback_thread.alsaUnderruns() > 0)
        std::cerr << "[warn] ALSA playback underruns (audible glitches): "
                  << playback_thread.alsaUnderruns() << "\n";

    // ── Write WAV ─────────────────────────────────────────────────────────────
    // recordedAudio() holds everything the playback thread consumed — identical
    // to what the old single-threaded loop accumulated in `recorded_audio`.
    bool success = WavWriter::write(
        "recorded.wav",
        playback_thread.recordedAudio(),
        sample_rate,
        channels
    );

    if (!success) {
        std::cerr << "WAV save failed" << std::endl;
        return 1;
    }

    std::cout << "Saved recorded.wav ("
              << playback_thread.framesPlayed() << " frames)\n";

    return 0;
}