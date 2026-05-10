# 

```bash
rm -rf build

mkdir build
cd build

cmake ..
make

```

## Copying samples vs frames:

Samples approach is the safer and more correct general-purpose approach, especially if we later move beyond mono audio (channels = 1).

The key issue is this:

ALSA/audio APIs usually report captured data in frames  
A frame = one sample for each channel  
Memory copying/insertion into int16_t buffers happens in samples  

For example:
```
mono:
1 frame = 1 sample
stereo:
1 frame = 2 samples
5.1 audio:
1 frame = 6 samples
```
So confusing frames and samples creates subtle bugs once channels > 1.


This logic scales correctly for:

* mono
* stereo
* multichannel


```cpp
int to_copy_frames  = std::min(frames_captured, remaining_frames);
int to_copy_samples = to_copy_frames * channels;

// then
recorded_audio.insert(
    recorded_audio.end(),
    chunk.data(),
    chunk.data() + to_copy_samples
);
```


```cpp
std::vector<int16_t>
```
stores raw PCM samples.

So memory operations:

memcpy
insert
indexing

also must use sample counts.

| Operation                       | Use     |
| ------------------------------- | ------- |
| ALSA/audio API interaction      | frames  |
| Memory copy/index/vector sizing | samples |


frames * channels = samples

every time we move between:

API logic
memory logic

for reducing overhead we can optionally do:

```cpp
std::vector<int16_t> recorded_audio(total_frames * channels);
std::vector<int16_t> chunk(frames_per_buffer * channels);

int write_index_samples = 0;

// in the while loop

int to_copy_samples = to_copy_frames * channels;

std::memcpy(
    recorded_audio.data() + write_index_samples,
    chunk.data(),
    to_copy_samples * sizeof(int16_t)
);

write_index_samples += to_copy_samples;
```

## ```wav_writer```

Compilers insert padding bytes for alignment.

we must use: ```__attribute__((packed))```

So: sizeof(WAVHeader) might become:
44 46 48 52 depending on platform.


Then this line becomes dangerous:
```cpp
file.write(
    reinterpret_cast<char*>(&header),
    sizeof(WAVHeader)
);
```
because we may write garbage padding bytes into the WAV header.

That can produce:
corrupted WAVs
incompatible WAVs
players refusing the file
incorrect metadata

with ```static_assert(sizeof(WAVHeader) == 44)```
compilation FAILS if the compiler changes layout.


### Header initialization:

Using:

```std::memcpy(header.riff, "RIFF", 4);```

Advantages:
explicit
safe for packed structs
works on older compilers
avoids constructor complexity

Treat struct as exact binary protocol layout
like for:
WAV
BMP
network packets
embedded systems
device protocols

For cross compiler portability:

```cpp
#pragma pack(push, 1)
struct WAVHeader {
    char riff[4] {'R','I','F','F'};
    ...
};
#pragma pack(pop)

static_assert(sizeof(WAVHeader) == 44);
```


### audio_recorder

ALSA interleaved mode means:
```
L R L R L R ...
```

```cpp
// Heap allocation
snd_pcm_hw_params_malloc(&params);
// ...
snd_pcm_hw_params_free(params);
```
or on stack:
```cpp
snd_pcm_hw_params_alloca(&params); // automatic cleanup, no manual free
```


## Building, Debug commands

```cmake
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

set(CMAKE_CXX_FLAGS_DEBUG "-O0 -g")
set(CMAKE_CXX_FLAGS_RELEASE "-O2")
```

```bash
cmake -DCMAKE_BUILD_TYPE=Debug ..
```
```bash
cmake -DCMAKE_BUILD_TYPE=Release ..
```

```
gdb ./audio_capture


break main
run
next
step
print variable
backtrace
continue
quit
```

```
valgrind ./audio_capture
valgrind --tool=memcheck --error-exitcode=1 ./audio_capture 2>&1 | head -60
```

```cmake
target_compile_options(audio_capture PRIVATE
    -fsanitize=address
    -g
)

target_link_options(audio_capture PRIVATE
    -fsanitize=address
)
```

```bash
rm -rf build

mkdir build

cd build

cmake ..

make
```



## Streaming

Later upgrade would be:

ring buffer
separate audio threads
lock-free queue

lock-free ring buffer


Max consecutive: 3 — three 8ms sleeps in a row = 24ms gap at most. The ALSA hardware buffer at 512 frames is ~10ms, but snd_pcm_writei being non-blocking means the kernel DMA buffer is typically much deeper than one period. No glitch.
No ALSA underruns — the [warn] line never appeared.
480256 / 48000 = exactly 10.005s — sample-accurate.
1219 waits / 938 periods ≈ 1.3 waits/period — steady state, not growing, consistent with the previous run. Just the scheduler waking the playback thread slightly before capture pushes the next slot.



## Only circular ring buffer version ```main_single.cpp```

```cpp
// ── Circular (ring) buffer ────────────────────────────────────────────────
    //
    // Why bother in a single-threaded loop?
    //
    //   captureFrames() can return fewer frames than requested (short read) or
    //   fail and return 0 — without a buffer, we'd either play silence for that
    //   period or skip it entirely.  The ring lets us decouple "how much was
    //   captured this iteration" from "how much we hand to the player":
    //
    //     • capture always pushes whatever it got
    //     • playback only pulls when a full period is available
    //
    //   This gives the same smoothing benefit as the threaded version without
    //   any of the concurrency complexity.
    //
    // CAP = 16 slots × 512 frames / 48000 Hz ≈ 170 ms — plenty for a
    // single-threaded loop where producer and consumer alternate in lockstep.
    // Must be a power of two (ring_buffer.hpp enforces this).
    // ─────────────────────────────────────────────────────────────────────────
    static constexpr std::size_t RING_CAP = 16;
    RingBuffer<std::vector<int16_t>, RING_CAP> ring;
```


prefill

Why the underruns happened: in a single-threaded loop, captureFrames blocks for ~10ms (one ALSA period). During that time the playback hardware buffer is draining with nothing being written to it. By the time playFrames is called, the DAC has already starved → EPIPE. The ring buffer couldn't help because the problem isn't what gets played, it's when.
The fix — pre-fill before starting playback: capture PREFILL_PERIODS = 8 periods (≈85ms) silently into the ring before the main loop touches the player. When playback starts, the ring already has 8 slots of audio. Now each blocking captureFrames call consumes at most 10ms of that cushion, and playFrames immediately refills it — the DAC never runs dry.

```cpp
// ── Pre-fill: capture N periods before starting playback ─────────────────
    // The ALSA playback device needs data in its hardware buffer before the
    // first snd_pcm_writei, otherwise every subsequent call arrives "late"
    // relative to the hardware clock → EPIPE cascade.
    //
    // We capture PREFILL_PERIODS silently (no playback) to build up a cushion
    // in the ring.  Playback then starts with the buffer already full, so the
    // DAC never starves between the blocking captureFrames() calls.
    //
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
```