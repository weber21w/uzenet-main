# ROM sound-driver notes

Supported ROM SHA-256:
`164223b3c2e0e081f7908a6a6828b23f0e75934f215e98b1094958bb96ec51a4`

The image is 262,144 bytes, divided into sixteen 16 KiB banks. Sound code and
data occupy bank 6 at ROM offset `$18000`, mapped to CPU `$8000–BFFF`.
The fixed-bank code at `$019D` loads bank 6 into `$FFFF`, then calls `$8000`
at `$01A2`. Other calls to `$8000` use other banks and must not be mistaken
for audio entry points.

| CPU address | Observed role |
| --- | --- |
| `$8000` | Driver update entry |
| `$8097` | Priority selection from request slots `$DE06–DE08` |
| `$80FF` | Dispatch selected request at `$DE05` |
| `$814F` | Music request path; subtracts `$81` |
| `$817C` | SFX request path; subtracts `$90` |
| `$83EF` | Clear driver state and silence PSG |
| `$8402` | Send ten-byte PSG reset sequence via OTIR to port `$7F` |
| `$843D` | Tone-period lookup data |
| `$8521`, `$852B` | Low/high tone-period writes |
| `$8548` | Attenuation write |
| `$87AF` | Noise-control write from sequence data |
| `$8AD5` | Request-priority data |
| `$8B09` | Music tempo lookup |
| `$8B16` | Music descriptor pointer table |
| `$8B30` | SFX descriptor pointer table |

Driver channel states begin at `$DE40`, `$DE70`, `$DEA0`, `$DED0`, `$DF00`,
`$DF30`, and `$DF60`, with 48-byte spacing. The update code treats the first
four as music and the latter three as effect states. Channel flags coordinate
effect takeover/release; independent final-channel snapshots are insufficient
to reproduce arbitrary overlapping effects without further work.

The extractor maps bank 6, invokes `$83EF`, writes a request to `$DE08`, and
calls `$8000` once per synthetic frame. Each invocation must return through
a sentinel within a bounded instruction budget, and all output ports must
be `$7F`. The resulting `.psg` records are a one-byte write count followed by
that frame's ordered raw PSG writes. The first record includes reset writes.
There is no loop marker or container header in this diagnostic format.

The driver checks requests below `$90` as music; its music tables contain
thirteen entries corresponding to `$81–8D`. The SFX dispatch handles `$90–AC`.
This establishes accepted driver commands, not when gameplay uses each one.
The current harness does not exercise control commands `$B0–B4`, the separate
`$DE09` request path, region-dependent cadence at `$DE03`, or concurrent requests.

The first scan incorrectly suggested that all relevant dividers were at
least 13 because it considered only audible **tone** channels. Tracking the
noise channel's effective clock revealed sub-8 dividers in SFX 90/94/9A.
Keep that noise-clock check when changing the mixer or extraction tooling.


## Native SFX polish

`tools/compile_effects.py` reads priorities at `$8AD5 + (command & 127) - 1`,
runs each of the five used effects until all original SFX states release, and
captures music-state takeover bit 2 at `$DE40 + channel * 48`. The last release
frame retains the previous ownership mask so its silence is not replaced by
background music. The ROM initializer's global reset is excluded from SFX
streams; each native effect starts with its own local silent register state.

| Command | Native event | Priority | Fields | Owned PSG channels |
| --- | --- | ---: | ---: | --- |
| 90 | Attack | 32 | 5 | tone 2 and noise |
| 91 | Hurt | 48 | 6 | tone 2 |
| A0 | Kill | 103 | 14 | tone 2 and noise |
| 98 | Shield | 37 | 11 | tones 1 and 2 |
| 96 | Pickup | 101 | 19 | tone 2 |

Channel indices are zero-based. Priorities arbitrate simultaneous requests and
requests arriving during playback. Equal priority restarts, as with the source
comparison at `$80B6`. Lower requests are discarded, not queued for later.
The native player still runs a single selected effect. It does not reproduce
all three original effect states or arbitrary compatible overlaps. On release
it restores the ongoing music register state immediately, an intentional native
adaptation rather than waiting for the original driver's next note boundary.

Noise-register resets follow the owner: a hidden music noise write cannot
restart the effect LFSR; returning noise to music reinstalls its generator.
The HSYNC synthesis, gain curve and supported-divider rules are unchanged.
`tests/test_effects.c` checks the player against uncompressed driver captures,
with an audible background to reveal premature ownership release, and exercises
priority, preemption, retrigger, pause and a hidden music-noise write.

During normal SD map transfers, `bundle_service()` advances audio once per
video field between SPI transactions while continuing UART service. The main
loop consumes these fields so neither music nor simulation catches up in a
burst after loading. Pause/map/dialogue keep their existing mute-and-suspend
behavior. The mixer ISR continues to perform no SPI accesses.
