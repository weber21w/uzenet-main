# Barbarian for Uzebox

Continuing on Linux: start with [HANDOFF.md](HANDOFF.md) and
[the transfer/hash snapshot](HANDOFF_STATE.json), dated 1 November 2026.

GPL-3.0. Development port using the retained Amiga-remake gameplay, SFA2-style
SPI video and audio, and UzeNet prediction/rollback networking.

The full-blood ROM is **`default/BARBARIN.UZE`**; the censored ROM is
**`default/BARBCENS.UZE`**. Copy either or both to the SD root, retaining their
8.3 filenames; graphics, sound and music data are appended inside each ROM.
Requires an SD card and **128 KiB SPI RAM**.

Published [build 22](https://uzenet.us/roms.html#barbarian) offers both editions,
with all assets embedded. It includes resident music without gameplay music SD
streaming, continuous audio through VSYNC, corrected Amiga-derived gameplay and
animation timing, the [bell-pause correction](docs/pause-menu-redraw.md), and
[restored neck-swing and immediate defeat-laugh cues](docs/restored-audio-cues.md).
The official catalog selects the full edition. Both edition downloads, source,
checksums and emulator verification are linked from the downloads page.
Physical hardware validation remains outstanding.

Simulation runs at nominally 50 Hz. Rendering preserves unchanged images and
smooths movement; a 20 ms deadline for every newly drawn frame remains unfinished.
Measured limits are documented in the [final optimization pass](docs/release-optimization-pass.md).

## Controls

| Context | Controls |
| --- | --- |
| Combat | D-pad moves; B or Y is the original action button |
| Title | Up/Down selects Solo, Local Versus, UzeNet Online or Controls; B/Start confirms |
| Menus | B confirms; Y returns |
| In-game pause | Start opens Back/Quit; the player who opened it controls the menu |
| UzeNet | Controller 1 Start+Select joins/leaves; each console supplies its own controller 1 |

Testing shortcuts are removed. Title inactivity starts the original demo AI
after 30 seconds; any input on either controller returns to the title.
Pause freezes gameplay and the pending death-bell countdown. An existing bell
finishes its tail, music continues, and resume preserves the remaining delay.

## Build

Use the AVR/Uzebox toolchain under WSL:

```sh
cd /mnt/c/uzebox-master/demos/Barbarian/default
make
```

Normal builds pack the **current editable PNGs** directly. They preserve manual
pixel edits. `make media` is the explicit original-resource reimport path and
can overwrite conversion inputs; use it only when that reimport is intended.

`make editions` builds two self-contained ROMs:

- `default/BARBARIN.UZE`: blood and decapitation enabled.
- `default/BARBCENS.UZE`: no blood effects or decapitation;
  fatal strikes use the existing intact-body knockout and cleanup sequence.

Copy either or both UZEs to the SD root, retaining their filenames.
No separate runtime data files are required.
Each file is padded and contains all asset/music data via packrom `dependency=`.
The edition builder leaves both ROMs under `default/`, with per-edition debug
artifacts under `default/editions/`.
`make BARB_PUBLIC=1` builds just the public edition; the default is `BARB_PUBLIC=0`.
Both consoles must use the same edition for UzeNet. See [edition details and
validation](docs/public-display.md).

`BARB_NET=0 make` omits networking. `BARB_SID=0 make` selects effects only.
The shared UzeNet sources default to `/mnt/c/uzenet-master/custom-firmware`;
override `UZENET_DIR` if installed elsewhere.

`make clean` removes reproducible object files, preprocessed assembly and
Python caches. It retains the current ROM/ELF/symbols, editable assets,
original references and validation reports. The next `make` rebuilds its inputs.

## Current backend and resources

| Resource | Used | Capacity |
| --- | ---: | ---: |
| Application flash (original) | 61,330 bytes | 61,440 bytes |
| Application flash (public display) | 58,736 bytes | 61,440 bytes |
| Static internal SRAM | 3,666 bytes | 4,096 bytes |
| Reserved SPI RAM | 130,986 bytes | 131,072 bytes |

Static SRAM leaves 430 bytes for stack; observed stack margins are recorded
with each validation run. SPI RAM has 86 unreserved bytes. The build
rejects overlapping regions and oversized ROMs.

- Video: a 160x128 viewport into the 214-pixel scaled stages, packed 4bpp world
  framebuffers, scrolling and foreground-column occlusion. Resident poses and
  per-buffer history limit background repair to changed spans.
- Audio: streamed, simplified SID music plus two resident ADPCM2 effect lanes.
  Music/SFX gains are 32/88/88, with saturation. All 24 effects are included.
- SPI: the hardware-working transfer cadence is at least 18 CPU clocks between
  writes and 17 from write to read, with explicit sequential RAM initialization.
  See the [hardware investigation](docs/hardware-white-screen.md) and
  [transfer optimization](docs/spi18-transfer-optimization.md).
- Networking: four-frame prediction/repair, SPI snapshots, settled checksums,
  shared pause/Back/Quit and scene barriers. Both players must use the same ROM.
  This follows SFA2's design and does not use the desktop GGPO library.

## Source and artwork

- `Barbarian.c`, `barbarian_*.inc`: retained gameplay and source-derived handlers.
- `platform/`: the current renderer, AVR assembly, audio and private kernel.
- `network/`: UzeNet adapter and integration notes.
- `resources/gfx/`: editable stages, fighters and ending PNGs.
- `data/`: packed assets, generated layouts and source-audit outputs.
- `reference/`: preserved original-source material.
- `tests/`, `tools/`: validation and asset/build tools.

See [background editing](docs/background-editing.md),
[fighter details](docs/fighter-details.md),
[ending behavior](docs/ending.md) and
[C64 reference findings](docs/c64-reference.md).

## Validation and release state

From `default/`, the source/model checks include:

```sh
make check-logic check-network check-audio check-pause
python3 ../tests/check_release_audio_controls.py
python3 ../tests/check_spi_transfers.py
python3 ../tools/audit_spi_scanout.py
```

The Windows native pause regression is `python tests/check_pause_native.py`;
it uses the API-enabled CUzeBox in `../SFA2/default`. The two-console test is
`tests/check_network_room.py`, using the headless Linux emulator and local test services.
These native harnesses exercise actual AVR code, menus, audio and SPI RAM.

Exact-ROM hashes and frozen evidence identify which build each report tested.
The preceding bell-fix evidence is `build/pause-bell-summary.json`; cleanup and
subsequent assembly verification are under `build/cleanup-20261031/`.
Emulator checks do not establish a worst-case frame-rate guarantee or Internet
loss/jitter behavior. The physical diagnostic established the working stock
SPI transfer path; the latest local changes still require normal playtesting.

Published downloads: [ROM](https://uzenet.us/api/roms/29/download) and
[build 21 source](https://uzenet.us/try/barbarian-source-build21.zip).

Older measurements, implementation experiments and release checkpoints are
retained in [development history](docs/development-history.md).

Latest local optimization and Linux verification: [2 November cached-row notes](docs/optimization-20261102-rows.md).
