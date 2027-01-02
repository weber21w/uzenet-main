# Qbert NES co-op on stock Mode 74

The active cartridge uses gameplay translated from the supplied NES version,
with the unmodified Uzebox Mode 74 renderer and simultaneous local/Uzenet co-op.
The AVR runs native gameplay and video. The ESP handles networking.

## Build and deploy

```sh
make -C mode74
```

Copy **only `mode74/QBERT.UZE`** to the SD card. The padded cartridge
contains the flash artwork and its concatenated packrom `dependency=` payload,
including the NES sound sequences and gameplay tables. Keep the exact filename
**QBERT.UZE** at the SD root. The existing 128 KiB SPI RAM is required. The
loader checks the payload and copies it into SPI RAM once; gameplay makes no
SD reads. No separate runtime data files are needed. Both online
consoles must use the same cartridge and provisioned compatible Uzenet firmware.
Wi-Fi credentials and identities are not stored in the cartridge.

The legacy `default/Qbert.uze` ESP graphics build is unchanged and uses a
separate matchmaking identity. The preceding PICO-8 Mode 74 version is retained
locally in `build/mode74/pico8-stable/` as a development fallback.

## Gameplay and controls

Movement curves, hop speeds, enemy spawning/AI, collisions, cube rules, score,
extra lives and round bonuses come from the NES cartridge. There are nine
levels with four rounds each, including two-hit and reversible cubes.

The NES game normally alternates players. This version updates both player
slots every tick with a shared board, score and five initial team lives. A
fallen teammate revives beside a living player. A team wipe spends one life.
NES controller calibration and tutorials are replaced by the native menu;
finishing all 36 rounds displays a team victory.

- Up/Down: select **LOCAL PAIR** or **UZENET ONLINE**.
- B on the menu: choose starting level 1–9.
- Left/Right on the menu: Full, Compact or Short view. Compact is the default.
- A or Start: begin.
- D-pad during play: the NES four diagonal hops.
- Local: both controllers play simultaneously.
- Online: each console controls its assigned orange or blue player.
- Start+Select: return to the menu. B also exits the online lobby.
- Start: retry after a network error.

## Native translation and graphics

The supplied ZIP contains a compiled NES ROM, with no source. The build-time
translator resolves its gameplay instructions, branches and jump tables into
native AVR code. An instruction interpreter is used only by host equivalence
tests. The cartridge contains no NES CPU/PPU/APU emulator. See
[the implementation notes](nes/README.md) for the original routine addresses,
native hooks and the scope of the comparisons.

The game now uses the supplied NES graphics: **89 flash board tiles, 42 font
tiles and 70 shared sprite segments**. The converter decodes the original CHR
pixels and 70-entry metasprite table, including directional poses, long Coily
frames, side walkers, flat discs and death effects. Game art and alphanumeric
glyphs come from the NES cartridge; punctuation completes the native menu font.
The active renderer no longer uses PICO-8 artwork.

Added coloring uses separate orange/cyan teammates, enemy-family palettes,
silhouette highlights, shaded cube faces and nine level palettes. Player two's
color is checked after RGB332 quantization against the starting cubes. All
coloring is precomputed in flash; there is no per-pixel recoloring work at run
time. Actor poses are up to 8-by-20 pixels, retaining the original frame origins.
Wider horizontal NES poses are adapted to the eight-pixel native sprite width.

NES music and sound effects are converted from the sound driver and data in
that same supplied cartridge. All 69 sound requests are included. The native
menu plays the original menu music; starting a game plays its round-intro
jingle. Original gameplay requests trigger hops, enemies, falls, disc rides,
bonuses and round-clear sounds; native game-over and victory screens play the
corresponding NES music. Persistent high scores remain unimplemented.

The converter runs the original `CC56`/`CC8E`/`CE3C` routines at build time,
resolves sweeps and triangle counters, detects loops and emits six independent
logical voice streams. The AVR preserves the original request priorities and
auxiliary pulse/noise overlays. Three wavetable channels and the stock 15-bit
noise mixer render those streams. This is an adaptation to the Uzebox mixer,
not cycle-exact NES APU emulation: controls run at the video field rate and
high-frequency NES noise is limited by the roughly 15.7 kHz output sample rate.
The AVR stores five 256-byte waveform pages in flash.

Audio sequencing and SPI reads run in main, once per video-field fence. The
stock music ISR callback is empty; the fixed-cost scanline mixer retains its
normal video/UART timing. Read-only gameplay data is cached as the complete supplied `0x8000..0xCA84`
range, so indexed reads do not depend on inferred table bounds. Sound state occupies 97 reserved bytes at `0xD9F`,
between the row selector and palette, outside the canonical game state. Music
keeps advancing during network buffering and every field of ESP reset/startup
without affecting game checksums. Build 2 shares the same presentation clock
between those startup waits and the main loop, preventing a held menu note
while the coprocessor resets. SRAM usage and graphics are unchanged.

Cubes change tile references immediately. Actors retain depth sorting and
masking behind the board. The stock blitter has 32 RAM tiles; the renderer
reserves the full tile footprint for remaining actor segments and aligns a sprite to the tile grid
if an otherwise busy scene would exhaust the pool.

| View | Logical rows | Physical lines |
| --- | ---: | ---: |
| Full | 128 | 180 |
| Compact | 112 | 160 |
| Short | 96 | 144 |

Shorter views scroll with the team and can expand their logical height to keep
separated teammates visible. Physical scanout length stays fixed. This changes
presentation without changing movement, board boundaries or simulation state.

## Timing and Uzenet

Local emulator measurements run NES gameplay at approximately **60 fps and
60 Hz simulation in all three views**. Native moving-scene drawing takes
approximately 2.3–2.6 ms with sound enabled in the recorded moving scenes. These are measurements of the recorded scenes, not a
universal frame-time bound.

Uzenet uses the retained v6 slim input stream over UART v4 at 115200 baud.
The queues hold 16 samples each, with a negotiated 4–8-frame input lead.
Playout advances once per video field. Missing teammate input pauses the game
while the buffer refills. State checkpoints run every 64 ticks using the exact
AVR FNV-1a implementation. This build uses the `QBERTN74` matchmaking identity
and a fingerprint of its native simulation, rendering and network sources.

The paired-console test checks independent controls, different viewport choices,
matching canonical state and an independent Python checksum. It requires
1,200 consecutive fields per starting level (one and nine), with zero starved or doubled simulation fields and
approximately 60 fps/60 Hz. The audio-enabled run also holds all four mixer
channels active with original NES music during level-nine co-op. It reports no
skipped sound updates, dropped requests or DAC rail samples. The final run
passes at 60.054 Hz with identical
1,377-byte state and zero starved/doubled fields. See the report selected by
`verification/latest-mode74-network.txt` for the final cartridge hash and
measurements. It advances both instrumented emulator clocks by paired NTSC
fields; this is a console-cycle benchmark, not host wall-clock throughput.
Build 2 also passed two independent guest browsers through the live Uzenet
service: independent controls, seven matching checkpoints, three complete
checksum-validated states and return to the menu. That headless pair ran at
about 19.2 simulation ticks per host second with some input-buffer refills; it
does not establish stable 60 Hz browser throughput. An earlier Build 1
connection timed out with E7; later attempts connected, so that intermittent
settings-negotiation failure remains undiagnosed. Physical consoles and
geographically separated WAN clients remain untested. See
`verification/publish-build2/` for the release-specific reports.

## Memory and verification

The cartridge occupies a 61,295-byte application span, including the artwork
at flash `0xD100`, within the padded 60 KiB application area. The final `.uze`
is 122,444 bytes including header, padding and the 60,492-byte dependency payload.

The NES canonical state is 1,377 bytes on AVR. Ordinary data/BSS uses 1,733 bytes. Fixed video/audio workspaces add 1,840
bytes, for 3,573 reserved bytes. These regions are checked by the packaging script against the Mode 74 RAM
boundaries. The main stack has its separate 496-byte safe region.

The gameplay checks cover 27,000 native/interpreter comparison ticks, independent
Python 6502 routine comparisons, all 36 round transitions, shared score,
simultaneous hops, revival and team lives. The renderer sanitizer test covers
81,000 gameplay ticks and 49,203 frames across all rounds and views, including
full object pools at 64 alignments. It peaks at 32 of 32 RAM
tiles and exercises the alignment fallback. The harness includes all source
poses at screen edges, the maximal valid three-segment Coily pool, and the
stock blitter's full allocation for transparent segment padding. These are safety/capacity tests.

```sh
python3 tools/nes/graphics.py
python3 tools/nes/compile.py
python3 tools/nes/audio_assets.py
python3 tools/nes/check.py
python3 tools/nes/check_audio.py
python3 tools/mode74/check_game_renderer.py
python3 tools/mode74/check_game.py --output verification/nes-graphics/local
python3 tools/mode74/check_game.py --view 0 --output verification/nes-graphics/local-full
python3 tools/mode74/check_game.py --view 2 --output verification/nes-graphics/local-short
python3 tools/mode74/check_game_stream.py
python3 tools/mode74/check_game_network.py --moving
python3 tools/mode74/check_game_network.py --moving --level 9 --music-stress
python3 tools/mode74/check_game_package.py
```

The audio-enabled combined record is `verification/nes-audio/results.json`.
Sound conversions and player comparisons are in `verification/nes-audio/assets.json`
and `verification/nes-audio/player.json`. Captured music and gameplay WAV files
are verification artifacts, not additional deployment files. Reports include
`verification/nes-gameplay.json`, `verification/nes-graphics/local*/results.json`,
`verification/mode74-stock-renderer.json`, `verification/mode74-stock-stream.json`,
`verification/mode74-stock-package.json` and the selected network report.
Network tests use private loopback services and temporary identities.

Historical rendering experiments: [stock probe](PROBE.md) and
[custom kernel/cache investigation](PROGRESS.md).
