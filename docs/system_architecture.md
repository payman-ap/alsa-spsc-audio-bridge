
## Current Audio Pipeline


```
USB Microphone
      ↓
USB Audio Driver
      ↓
ALSA Kernel Ring Buffer (DMA memory)
      ↓
snd_pcm_readi()
      ↓
std::vector<int16_t> chunk
      ↓
The RingBuffer<std::vector<int16_t>>
      ↓
snd_pcm_writei()
      ↓
ALSA Playback Ring Buffer
      ↓
Speaker

```

## Audio Format

I have selected:

```
SND_PCM_FORMAT_S16_LE
```
which is:

| Part | Meaning               |
| ---- | --------------------- |
| S16  | signed 16-bit integer |
| LE   | little-endian         |

Using:

| Property          | Value         |
| ----------------- | ------------- |
| Sample rate       | 48000 Hz      |
| Channels          | 1             |
| Frames per buffer | 512           |
| Sample format     | int16         |
| Endianness        | little-endian |

### sample -> frame -> chunk -> buffer

each sample 16 bits = 2 bytes which is stored as: int16_t giving a range of `-32768 → +32767`
Mono: 1 channel > 512 x 2 bytes = 1024 bytes for every capture chunk  
`frame0=[L0 R0]` for stereo but here `frame0=[L0]`

chunk = frames_per_buffer x channels

Continuous memory layout:

```
Sample0  Sample1  Sample2 ...
[2B]     [2B]     [2B]
```
Example:
```
1000  -> 0x03E8
-2000 -> 0xF830
3000  -> 0x0BB8

E8 03 30 F8 B8 0B
```
If stereo existed: L0 R0 L1 R1 L2 R2 because we have: `SND_PCM_ACCESS_RW_INTERLEAVED` and `snd_pcm_readi()`
not: Buffer 0: L0 L1 L2  Buffer 1: R0 R1 R2 then we'd have `snd_pcm_readn` or `snd_pcm_writen()`


### ALSA kernel buffer:

period size (Chunk) = 512 frames 

ALSA internally usually chooses: `buffer_size = several periods`

Typically:
2 periods
4 periods
sometimes 8

Then: `4 × 512 = 2048 frames`
at 48 kHz: `2048 / 48000 = 42.7 ms`

So kernel DMA ring may be:

* ~4 KB memory
* ~40 ms audio

depending on driver negotiation.

```
DMA BUFFER (2048 frames)

[----512----][----512----][----512----][----512----]
      ↑
   one period
```

### Application Ring Buffer

`RING_CAP = 16` Each slot contains: `std::vector<int16_t>`  
then each vector approximately:

512 samples
1024 bytes

Total ring audio capacity: `16 × 512 frames = 8192 frames`  

Latency at 48kHz: `8192 / 48000 = 170.7 milliseconds`

Actual memory used: Per chunk: 1024 bytes , 16 slots: 16 KB audio payload plus vector metadata.

Chunk size selected equal to period size:  
reading: **exactly one ALSA period into one vector chunk**

```
1 ALSA period
      ↓
1 snd_pcm_readi()
      ↓
1 chunk vector
      ↓
1 ring-buffer element
```

### Multi-thread:

```
CAPTURE THREAD
   |
   |  (writes audio + publish index)
   v
[ atomic write_idx ]
[ slot buffer memory ]> SAME ring object in memory
[ atomic read_idx ]
   ^
   |  (reads index + consumes audio)
PLAYBACK THREAD
```

Still No backpressure strategy (only drop)



