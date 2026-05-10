# alsa-spsc-audio-bridge

A high-performance, low-latency C++ audio engine designed to bridge ALSA capture and playback using a **lock-free Single-Producer Single-Consumer (SPSC) ring buffer**. This project demonstrates real-time audio threading techniques to minimize jitter and avoid audible glitches during concurrent full-duplex audio processing.

## Features

* **Multi-Threaded Architecture:** Utilizes dedicated `CaptureThread` and `PlaybackThread` to decouple audio I/O from processing.
* **Lock-Free Synchronization:** Employs a custom `RingBuffer` (SPSC) for thread-safe data transfer without the overhead of mutexes.
* **ALSA Backend:** Direct interfacing with the Advanced Linux Sound Architecture (ALSA) for fine-grained control over period sizes and sample rates.
* **Real-Time Diagnostics:** Monitors and reports ALSA underruns, ring buffer overruns, and scheduling jitter.
* **WAV Serialization:** Includes a robust `WavWriter` to save recorded PCM data into standard 16-bit RIFF/WAV format.

## 🛠 Project Structure

```text
.
├── include/
│   ├── audio_player.hpp     # ALSA Playback abstraction
│   ├── audio_recorder.hpp   # ALSA Capture abstraction
│   ├── capture_thread.hpp   # Producer thread logic
│   ├── playback_thread.hpp  # Consumer thread logic
│   ├── ring_buffer.hpp      # Lock-free SPSC implementation
│   └── wav_writer.hpp       # WAV file format utilities
├── src/
│   ├── audio_player.cpp     # Playback initialization and error recovery
│   ├── audio_recorder.cpp   # Capture configuration and overrun handling
│   ├── main_multi.cpp       # Multi-threaded entry point
│   ├── main_single.cpp      # Synchronous loop example
│   └── wav_writer.cpp       # Binary RIFF header construction
└── CMakeLists.txt           # Build configuration
```

## 🏗 Build Requirements

* **OS:** Linux (Requires ALSA).
* **Compiler:** C++17 or higher.
* **Dependencies:** ALSA development headers, CMake, and Build Essentials.

### Installation 

#### Fedora
```bash
sudo dnf install alsa-lib-devel gcc-c++ cmake make
```

#### Debian
```bash
sudo apt-get update
sudo apt-get install libasound2-dev build-essential cmake
```


⚙️ How to Build

```bash
mkdir build
cd build
cmake ..
make
```


### 📖 How it Works

1. **Initialization**: The `AudioRecorder` and `AudioPlayer` negotiate hardware parameters, such as sample rate and period size, directly with the ALSA driver.
2. **The Pipeline**:
    * **CaptureThread**: Continuously reads interleaved PCM frames from the hardware and pushes them into the `RingBuffer`.
    * **RingBuffer**: Acts as a lock-free queue, allowing the producer (capture) and consumer (playback) threads to operate independently.
    * **PlaybackThread**: Pops data from the ring buffer and writes it to the playback device while accumulating a copy for the final WAV output.
3. **Teardown**: Once the requested duration is met, the threads are joined, and `WavWriter` flushes the accumulated buffer to `recorded.wav`.

### 🚦 Diagnostics and Performance

The application provides a summary upon exit to help tune real-time performance:

* **Overruns**: Occur if the capture thread produces data faster than the ring buffer or playback thread can consume it (resulting in dropped data).
* **Underruns**: Occur when the hardware playback buffer runs dry, typically due to scheduling delays or system interrupts (resulting in audible glitches).
* **Ring-Empty Waits**: Measures how often the playback thread had to wait for the capture thread, providing a metric for system jitter.




