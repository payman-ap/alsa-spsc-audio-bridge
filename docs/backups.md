
single thread: main.cpp

```cpp
#include "audio_recorder.hpp"
#include "audio_player.hpp"
#include "wav_writer.hpp"

#include <iostream>
#include <vector>
#include <cstring>

int main() {

    const std::string device = "plughw:CARD=Audio,DEV=0";

    const unsigned int sample_rate_req = 48000;
    const int channels = 1;
    const int frames_per_buffer = 512;
    const int seconds = 10;

    AudioRecorder recorder(
        device,
        sample_rate_req,
        channels,
        frames_per_buffer
    );

    AudioPlayer player(
        "plughw:CARD=Device,DEV=0",
        sample_rate_req,
        channels,
        frames_per_buffer
    );

player.initialize();

    if (!recorder.initialize()) {
        std::cerr << "Init failed" << std::endl;
        return 1;
    }

    unsigned int sample_rate = recorder.getSampleRate();

    const int total_frames  = sample_rate * seconds;           // in frames
    const int total_samples = total_frames * channels;         // in samples

    std::vector<int16_t> recorded_audio;
    recorded_audio.reserve(total_samples);                     // reserve samples

    std::vector<int16_t> chunk(frames_per_buffer * channels);  // sized correctly

    int captured_frames = 0;

    while (captured_frames < total_frames) {
        int frames_captured = 0;

        if (recorder.captureFrames(chunk, frames_captured)) {
            if (frames_captured <= 0) continue;

            int remaining_frames  = total_frames - captured_frames;
            int to_copy_frames    = std::min(frames_captured, remaining_frames);
            int to_copy_samples   = to_copy_frames * channels;

            recorded_audio.insert(
                recorded_audio.end(),
                chunk.data(),
                chunk.data() + to_copy_samples   // copy samples, not frames
            );

            player.playFrames(chunk, to_copy_frames);

            captured_frames += to_copy_frames;
        }
    }

    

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

    std::cout << "Saved recorded.wav" << std::endl;

    return 0;
}
```






```
if (playback_thread.underruns() > 0)
        std::cerr << "[warn] playback underruns (ring-empty waits): "
                  << playback_thread.underruns() << "\n";
```


