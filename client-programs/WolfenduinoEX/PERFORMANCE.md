# Loading and frame profiling



The GET PSYCHED screen is presented before blocking SD reads. Loading begins

immediately; its time counts toward a 120-VSync (about two-second) minimum.

Only a short load waits afterward, servicing the audio rings while waiting.

The level map, sprites and selected music track still load in full.



Main-loop pacing measures the unsigned 16-bit VSync counter from the start of

the update. Work lasting two or more fields has no additional deliberate wait.

Short frames wait only for the remainder of the two-field budget. This retains

the approximately 30-update/sec ceiling. Movement and gameplay timers remain

update-based, so faster rendering also increases their real-time rate in slow

scenes; this change does not introduce a fixed-timestep simulation.



## Reproduce



From the project directory, using the API-enabled CUzeBox configured by CUZEBOX:



```powershell

python Tools/build.py --skip-assets --profile

$env:WOLF_PROFILE = '1'

python Tools/check_game_emulator.py

python Tools/build.py --skip-assets

python Tools/test_audio.py

python Tools/check_game_emulator.py

Remove-Item Env:WOLF_PROFILE

```



Always rebuild without `--profile` for the final ROM. The diagnostic build adds

six 16-bit SPI counters (12 bytes SRAM). The normal build keeps only debugger

labels, which consume no instructions or storage. No mixer timing changes are

made by these labels.



`build/adpcm/profile-spi.json` records wrapper transfer counts and diagnostic

stage timings. `profile-timing.json` records normal ROM timings, including

video/audio interrupt time. They are not exclusive CPU costs. The SPI counts

exclude direct assembly accesses, including video scanout, and include audio

refills performed inside foreground wrapper calls. The sequential counter adds

work per byte, so use the normal ROM for speed claims.



The harness performs a two-minute combat/movement stress route and then samples

12 stationary frames and 12 turning frames in the resulting scene. This is a

bounded scene sample, not a whole-game benchmark. It verifies immediate loading,

SPI fault status, audio underruns, door motion and stack guard space. Timing

reports identify their ROM by SHA-256.



The pacing unit test compiles the actual C pacing function with a controlled

VSync counter. It checks early, exactly-on-budget and over-budget frames, counter

wraparound, the splash duration, and a zero-length wait.



## Batched renderer



The deferred scene pass temporarily borrows the idle draw buffer: bytes 0–255

hold the map window and 256–511 hold wall descriptors. The video interrupt reads

the separate front buffer, so the displayed image is untouched. Map snapshots

are enabled only during cell/door projection, then invalidated. Four 64-byte

writes commit descriptors before the floor/ceiling pass overwrites scratch with

pixels. The raster pass reads descriptors eight columns at a time into a

16-byte stack buffer. Only one byte of persistent SRAM is added.



Map reads use four 64-byte bursts instead of individual cell transactions.

Descriptor writes use four bursts instead of up to one write for every depth

replacement; reads use at most 16 bursts instead of 128 single-column reads.

Audio is serviced at transfer boundaries, each map traversal row/column, and

at eight-column intervals while projecting accepted wall columns. The audio

interrupt and its fixed timing remain unchanged.



### Fixed-scene A/B results



The benchmark restores the same engine and SPI world snapshot before each

scene, renders two positions through eight compass directions, and repeats

each view twice. All 32 complete 1,024-byte framebuffers match the original ROM

exactly. Neither build has diagnostic SPI counters enabled. Timings include

video and audio interrupts and are averaged across the same views.



| Stage | Before | Batched | Time reduction |

|---|---:|---:|---:|

| Scene setup | 42.16 ms | 21.98 ms | 47.9% |

| Rasterization | 56.45 ms | 50.61 ms | 10.3% |

| Combined rendering | 98.61 ms | 72.59 ms | 26.4% |



The batched release stress run completed 1,169 updates in 7,200 video fields

(about 9.7 updates/sec), versus 909 (about 7.6/sec) for the prior build on the

same input schedule. That is about 29% more updates, but the faster simulation

changes encounters and camera positions; the fixed-view pixel comparison above

is the controlled renderer benchmark. Two doors and 34 SFX positions were

observed. No SPI faults or audio underruns occurred, and 198 stack-guard bytes

remained untouched during the stress route. A separate sweep then exercised all

51 SFX slots on both lanes (102 cases), including overlap with music, without

underruns. All 864 linked mixer timing cases and the native tests pass.



That benchmark ROM used 59,146 bytes of flash (2,294 free) and 3,527 static SRAM bytes

(569 left for stack). Assets and PAK are unchanged. This is emulator validation;

console performance has not been measured.



This measures rendering, not the entire update loop. It corresponds to about

36% more rendering throughput for these fixtures; game-update and presentation

costs still limit full-game FPS.



To reproduce the comparison (recording baseline replaces the saved fixtures):



```powershell

python Tools/build.py --skip-assets --unbatched

$env:WOLF_RENDER_BENCH = 'baseline'

python Tools/check_game_emulator.py

python Tools/build.py --skip-assets

$env:WOLF_RENDER_BENCH = 'batched'

python Tools/check_game_emulator.py

Remove-Item Env:WOLF_RENDER_BENCH

$env:WOLF_SFX_SWEEP = '1'

python Tools/check_game_emulator.py

Remove-Item Env:WOLF_SFX_SWEEP

python Tools/test_audio.py

```



Fixtures, framebuffer bytes, ROM hashes, and results are in `build/render-bench/`.

The native map test also verifies snapshot indexing across wrapped coordinates,

release before pixel-buffer reuse, and fresh data after a map-window change.



## Prior pacing-only build (before batching)



ROM SHA-256: `19e95fa87f7eedeb7f0f421a977beaea8556ddd21c392217d156a795574f3b36`.



Elapsed milliseconds per frame, averaged over 12 frames per condition:



| Stage | Stationary | Turning |

|---|---:|---:|

| World/player update | 12.015 | 12.055 |

| Scene setup / visibility / wall projection | 59.852 | 58.409 |

| Rasterization / sprites / weapon | 50.342 | 46.697 |

| Presentation, meter and trailing checks | 2.232 | 3.597 |

| Deliberate pacing wait | 0.001 | 0.001 |



Scene setup and rasterization account for about 88% of the sampled elapsed

frame time. In the diagnostic build's stationary sample, scene setup makes

about 746 wrapper reads for only 1,098 bytes, plus 128 writes of two bytes each.

Rasterization adds about 271 wrapper reads for 932 bytes. These counts include

audio refill reads; the diagnostic and release routes finish in different

positions, so the count and timing samples are not an exact paired comparison.



The next optimization candidates are batching map-window lookups and deferred

wall descriptors, followed by sprite/strip rendering. These measurements do

not yet separate SPI wire time from transaction setup, geometry arithmetic,

or interrupt cost; they identify candidates rather than promised speedups.



The release stress route advanced 909 game updates in 7,200 video fields

(about 7.6 updates/sec), with zero SPI faults or music/SFX underruns and 205

bytes of untouched stack guard. The earlier build advanced 867 updates on

that input schedule. Faster updates change positions and encounters, so this

is a regression check, not a controlled percentage speedup benchmark.



Loading began five video fields after the final menu input, including menu

processing and splash rendering. The first level's full load took about 24.25

seconds in this emulator. Removing the initial delay does not eliminate the

music transfer. No SD throughput or asset caching changes are included here.


The later original-audio import and its updated ROM/PAK validation are described
in [ORIGINAL_AUDIO.md](ORIGINAL_AUDIO.md).

The subsequent SD/video loading optimization is documented in [LOADING.md](LOADING.md).

The next renderer optimization, including detailed wall-raster timing and
byte-identical output checks, is documented in [RENDERING.md](RENDERING.md).
