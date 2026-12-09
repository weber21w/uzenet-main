# UzeNet Radio tunnel protocol v5

Radio uses `uzenet-room` tunnel 1. Audio, control, lists, metadata, and
diagnostics are multiplexed on the existing room connection. Protocol v5 is the
only accepted Radio protocol before the first public release; no earlier development
wire format is accepted.

## Mandatory capability handshake

Immediately after the normal UzeNet room login, a v5 client sends:

```text
Hello 5 FFFF
```

The four hexadecimal digits are client feature bits. The current client sends
`FFFF`. Older accepted clients use a subset of these features. The server answers with exactly eight bytes:

```text
byte 0  'V'
byte 1  server protocol version
byte 2  required client protocol version
byte 3  maximum server-to-client Radio payload
bytes 4..5 required current feature bits, little-endian
byte 6  minimum ADPCM depth
byte 7  maximum audio depth (8 means unsigned PCM)
```

Feature bits are:

```text
0001 adaptive 1..4-bit audio       0002 capacity-aware buffer reports
0004 station/track metadata        0008 server-side lists
0010 synchronized settings         0020 diagnostics
0040 station/track history          0080 fallback endpoints
0100 station-health information      0200 six assignable Radio Buttons
0400 spectrum                        0800 cumulative receive credit
1000 5..7-bit ADPCM                   2000 unsigned PCM8
4000 compact PCM packets             8000 checked cumulative credit markers
```

The client and server require protocol version 5. `Hello` is mandatory before any
other command or buffer report. The build-31 feature set, a 144-byte maximum payload,
and audio depths 1 through 8 must all be present for the current AVR client. A missing, malformed, or incompatible
capability exchange closes that server connection and triggers normal server failover.

A new `Hello` cancels the previous stream and search workers before resetting
transport credit. The client then sends `Startup` or `ResumeLast` explicitly;
audio from the previous session must not refill the new login window.

## Client to server

A binary firmware-debug body is `DBG`, byte `1`, page number `0..10`, then
24 bytes containing six little-endian 32-bit numeric diagnostic words (29 bytes
total). It is ignored before a valid Radio `Hello` and generates no status reply.
Radio forwards these pages after reconnect using the existing authenticated
Room tunnel. The receiver bounds each UID to 44 pages per minute and rotates two
private server log files at 1 MiB each. Reports are best-effort postmortems;
normal audio credit and delivery are unchanged.

ASCII commands are newline-optional:

- `Hello 5 FFFF`

- `Search <text>` and `PlayIndex N`
- `Curated` or `Curated <genre>`
- `Favorites`, `FavoriteAdd N`, `FavoriteDelete N`, `FavoriteMove N U|D`,
  `FavoriteRename N <name>`, `FavoriteRestore Missing|All`, and `PlayFavorite N`
- `Buttons`, `ButtonPlay 1..6`, `ButtonSetCurrent 1..6`,
  `ButtonSetIndex slot index`, `ButtonSetFavorite slot index`,
  `ButtonSetRecent slot index`, and `ButtonReset`
- `Recent`, `PlayRecent N`, `ResumeLast`, `Tracks`, and `TrackClear`
- `Stream <source>`
- `Restart`, `Stop`, `Pause`, `Resume`, and `Ping`
- `Info` and `Diag`
- `Startup`, `Settings`, `Quality`, `SetQuality Auto`, `SetQuality 1..4`
- `SetPolicy Balanced|Reliable|Quality|1|2|3|4`
- `SetSampleRate Auto|15720|31440`
- `SetVolume 0..150`, `SetTone Flat|Warm|Bright`,
  `SetNormalize On|Off`, and `SetAutoResume On|Off`
- `SetFrameSamples N` (`32..240`)

A source may contain up to four ordered HTTP(S) endpoints separated by `|`.
Each endpoint may be direct audio, M3U/PLS/XSPF, or HLS. Ordinary playlists are
resolved server-side; HLS is passed intact to FFmpeg.

### `B` client buffer report

The current client sends 16 bytes about once per second while a stream is requested:

```text
byte 0      'B'
bytes 1..3  buffered decoded samples, little-endian 24-bit
bytes 4..6  usable ring capacity, little-endian 24-bit
bytes 7..8  cumulative underruns, little-endian 16-bit
bytes 9..10 cumulative dropped/invalid audio packets, little-endian 16-bit
byte 11     flags: bit 0 playback started, bit 1 paused
bytes 12..15 cumulative received PCM credit, little-endian 32-bit
```

Buffer counts, capacity, and cumulative credit use the fixed high-rate PCM timeline
(31,469 nominal ticks per second). A
15,720-Hz packet reserves twice its decoded sample count; a 31,440-Hz packet
reserves its count. The client reports its detected usable SPI-RAM capacity.
These units remain fixed across rate changes.

## Server to client

All v5 replies are at most 80 bytes. The `V` reply is the capability record described above.

### `A` adaptive audio

```text
byte 0      'A'
byte 1      decoded sample count
byte 2      bits 0..3: depth 1..7 ADPCM, 8 unsigned PCM; bit 7: 31469 Hz
            bits 4..6 reserved, must be zero (clear rate flag: 15720 Hz)
byte 3      initial unsigned-PCM predictor/accumulator
byte 4      initial adaptive slope
bytes 5..   packed codes, oldest code in low bits
```

Every packet is independently synchronized. The legacy 80-byte profile has these maximum packet shapes:

| Depth | Samples | Bytes |
|---:|---:|---:|
| 1 | 240 | 35 |
| 2 | 240 | 65 |
| 3 | 200 | 80 |
| 4 | 150 | 80 |

Automatic quality begins at one bit. A new underrun or fill below 1/16 capacity
forces one bit. Fill below 1/8, damaging drops, or a sustained drain steps down.
Three stable reports at/above 1/4 step up one bit. The target is 3/8. Missing
feedback for four seconds after promotion fails safe to one bit.

### Compact PCM and credit recovery (build 31)

With features `4000` and `8000`, the client confirms `Link 447443/PCM128`
after the physical UART change. This limits the audio body to 128 bytes and
all Radio payloads to 144 bytes. PCM8 carries 123 raw unsigned samples in a
128-byte `A` packet, or 137 bytes including the inline `X` spectrum prefix.
PCM8 format depth is 8 (bits 0..3); bit 7 selects 31,469 Hz. Header bytes 3/4
hold CRC16-CCITT-FALSE over header bytes 0..2 followed by raw sample bytes.
Silence is 0x80. The AVR's exact high-rate output is 31,468.527 Hz.

After every 16 successfully sent audio packets the server sends:

```text
byte 0      'Z'
bytes 1..4  cumulative normalized audio endpoint, little-endian uint32
bytes 5..6  CRC16-CCITT-FALSE over bytes 0..4, little-endian
```

The endpoint includes the immediately preceding audio packet and wraps modulo
2^32. A valid marker replaces the client's receive-credit count; it does not
add samples to the playback ring. Missing whole packets therefore release their
stale in-flight credit on the next valid marker. CRC failure leaves credit
unchanged. The next buffer report still reports the actual retained PCM count.
The marker follows the same ordered stream as audio. A new Hello resets both
sides' counters; workers from an old stream generation cannot emit markers for
a new one. Clients without feature `8000` receive no markers. Legacy `3FFF`
PCM clients retain the wider `447443/PCM` profile.

### Other reply types

```text
S code text...      status: 0 OK, 1 ERROR, 2 INFO, 3 IDLE/ENDED
N text...           station identity
M text...           current track / ICY StreamTitle
R index text...     search or curated result, index 0..31
                    Search may prefix `[+ HTTPS MP3 128K]`; Curated may
                    prefix `[+ 2/3 MP3 245ms]`. `+` is healthy, `!` failed,
                    and `?` unknown or stale.
L count             search/curated list complete
F index text...     favorite row, index 0..15
E count             favorites complete
H index text...     recent-station row, index 0..7
J count             recent list complete
D ppm endpoint endpoint_count reconnects age
T index text...     cleaned track-history row, index 0..7
K count             track-history list complete
P policy volume tone normalize auto_resume
Q slot text...      Radio Button label, slot 0..5
W count             Radio Button list complete (currently 6)
```

`D` is exactly nine bytes:

```text
byte 0      'D'
bytes 1..2  signed server rate correction ppm, little-endian int16
byte 3      zero-based active endpoint index
byte 4      endpoint count
bytes 5..6  source reconnect count, little-endian uint16
bytes 7..8  milliseconds since last audio frame, little-endian uint16
```

Audio age is `0xffff` when no audio has yet been sent and saturates at `0xfffe`.

### `P` synchronized Radio settings

```text
byte 0  'P'
byte 1  quality policy: 0 Balanced, 1 Reliable, 2 Quality, 3..6 fixed 1..4 bit
byte 2  server volume percent, 0..150
byte 3  tone: 0 Flat, 1 Warm, 2 Bright
byte 4  normalization: 0 Off, 1 On
byte 5  automatic last-station resume: 0 Off, 1 On
byte 6  sample rate policy: 0 Auto, 1 15720 Hz, 2 31440 Hz
```

These fields are persisted under the `radio.*` namespace in the centralized
per-user preference file.

## Room sidecar envelope

The private AF_UNIX sidecar socket uses:

```text
uid_be16 tunnel_id payload_len_be16 payload...
```

UID 0 is reserved for sidecar broadcast and `0xffff` is the identity failure
sentinel; neither may identify a listener.

## Account preference persistence

The `Settings` and `Set*` Radio commands operate on the `radio.*` namespace in
the centralized UzeNet per-user preference file. The client protocol remains
application-specific; the storage format is shared server-side so another
UzeNet application can update its own namespace without rewriting Radio keys.


## High-depth extension (feature 0x1000)

Clients advertising `Hello 5 1FFF` receive maximum ADPCM depth 7; older
accepted feature masks continue to receive maximum 4. After successfully
switching the physical UART, send `Link 223460` to enable automatic 5–7-bit
quality and a 17,000-byte/s tunnel budget. `Link 115200` restores the legacy
four-bit / 10,000-byte/s limits. Unknown rates or clients without the new
feature are rejected. Every Hello resets link confirmation. Link commands
must precede Startup or playback commands on the same ordered stream.

Audio packets retain their five-byte header, with the sample-rate flag in
format bit 7. Five-bit packets carry up to 120 samples, six-bit packets 100,
and seven-bit packets 85. Client buffer credit and adaptive
quality feedback remain mandatory parts of the new client's negotiation.

High-rate delivery at every depth, and low-rate delivery at depths 2–7, is
capped at 1.03 times the selected source sample rate, in addition to the
wire-byte limit. Low-rate one-bit startup retains faster prefill. High-rate
quality is capped at two bits on 115200 or three bits on 223460.

### Sample-rate transitions

No new capability exchange gates this pre-release wire-format update. Deploy
server and client together. The source resampler and pending audio change at a
packet boundary. The AVR duplicates low-rate decoded samples into its fixed
31,469-Hz PCM timeline. This keeps old buffered audio at its original speed;
changing the most recently received rate never changes the speed of queued
samples. UART baud is independent of sample-rate selection.
