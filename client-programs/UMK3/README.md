# UMK3 for Uzebox

An eight-fighter development port built with extensive reuse of `../MortalKombat`.
The roster is Kano, Sub-Zero, Sonya, Liu Kang, Sektor, Cyrax, Stryker and Smoke.
Local versus and CPU play are supported. Native movement, collision, reaction,
combo and cancel behavior are recovered from the PS1 source and checked against
the supplied disc where possible. Story, bosses, morphing and extra characters
are outside this build's scope.

[Download the published single-file build](https://uzenet.us/api/roms/44/download).
Copy **only `UMK3.UZE`** to the SD card. Its padded program image contains the
concatenated graphics, sound and data payload through packrom's `dependency=`
support. No separate runtime data files are required. SPI RAM is required.
The public catalog identifies the currently published version; source work may
be newer. See `RELEASE.json` when present for a verified publication receipt.

## Current changes

* Frozen actors and clones cache their shaded pixels in unused SPI frame space.
* Source-present victim voices now play on the supported ground releases and
  Kano air throw's first bounce. Other reaction voices remain incomplete.

* Sub-Zero's clone creation, destruction and victim bursts use the supplied
  twelve-picture freeze animation with three-field holds and native multipart
  centers. Captured sprites and dirty-region drawing share the projectile path.

* Source-derived move, collision, reaction, corner, juggle and cancel rules
  retain the playable adapted CPU controller. The larger native CPU strategy
  prototype remains experimental and is disabled in the release build.
* Pause screen SPI writes and audio refill waits are corrected. The release
  uses the ordinary C/compiler/linker build, without instruction outlining or
  post-link code patches, and fits within the 61,440-byte application limit.
* Audio produces one mixed sample on every full HSync, including vertical sync:
  262 samples per raster field, approximately 15,734 Hz mono. Music and effects
  are resampled for that clock. Old 15,180 Hz banks cannot be reused accidentally.
* CPU combo continuations use the same native difficulty profile as reactions.
  A committed CPU special retains its chosen command when a failed threat
  reaction changes the random state midway through input.
* Ordinary air punches and kicks request their native voice group, reusing
  existing clips. Robots remain silent; impacts and announcers retain priority.

Input and simulation run at 60 Hz with a 30 FPS display target. Busy scenes can
fall below that display target. Emulator measurements show about 30 FPS at idle;
a native clone sequence averages about 24.4 FPS, with its camera-moving creation
phase around 20.1 FPS. Artificial simultaneous large effects are slower. These
figures are scoped measurements, and physical hardware remains untested.
The three-lane audio mixer retains its 240-cycle budget. Its AVR implementation is cross-checked against
[`tools/reference/audio_mixer.c`](tools/reference/audio_mixer.c), a portable C99
reference used by the host validation tools.

## Controls

| PS1 button | SNES button | Fight action |
| --- | --- | --- |
| Square | Y | High punch |
| Triangle | X | High kick |
| Circle | A | Low kick |
| Cross | B | Low punch |
| L1 / L2 | L | Run |
| R1 / R2 | R | Block |

Use the directional pad to move and crouch/jump. A/Start confirms in menus;
B backs out. Start pauses a local match.

## Build

Place this source in an Uzebox SDK checkout at `demos/UMK3`, alongside the
maintained `demos/MortalKombat` project. Use a real copy rather than a symlink:
build tools resolve their own paths to locate the SDK and sibling engine.
Prepare `../MortalKombat/build/actors` first; this port reuses its renderer,
headers, graphics layout, sound encoders and shared gameplay infrastructure.

Provide the locally supplied US PlayStation MK3 disc tracks and cue under
`assets/ps1-data/`. The verified executable is `SCUS_94201`, SHA256
`d8a0a07b40a630256e5da4c7205a5708fdec1f05d759a0b40dd861e26257eaf3`.
The disc and generated assets are excluded from this source distribution.

Provide the [UMK3 PS1 source](https://github.com/RetailGameSourceCode/UltimateMortalKombat3)
at `build/reference/umk3`, checked out at
`ad34af12e479e0643e47336024cca687f76f8314`. Keep its `src/` tree and layered
logo asset. This source is used for extraction and verification; its executable
is not compiled for AVR.

Dependencies are Python 3, NumPy/Pillow (`requirements.txt`), FFmpeg,
ImageMagick's `convert`, a host C compiler, and the SDK kernel and packrom.
The reproducible Linux build uses Microchip AVR GCC 15.1.0, package 4.0.0.52.
`AVR_BIN` can select an existing toolchain; otherwise the setup script installs
the SHA256-pinned official toolchain into `build/toolchains`.

```sh
python3 -m pip install -r requirements.txt
python3 tools/setup_avr_toolchain.py
python3 tools/build.py --build-dir build/candidate --no-install
```

To reproduce published Build8 exactly, prefix both build commands with
`MK_LINK_SEEDS=7,17,29,30`. Its independent clean build uses those same four
deterministic placements. Other placements may yield equivalent code with a
different byte layout and require their own validation.

The normal build defaults to the validated single LTO partition and searches
32 deterministic linker placements; the smallest linked image is packaged.
The output is the single padded `build/candidate/UMK3.UZE`. `make` builds and
installs to `default/UMK3.UZE`. Intermediate DAT/ALL/ELF files stay in `build/`.
`--reuse-assets` is useful for runtime iteration after a complete export.

## Validation

Emulator checks require the SDK's native `tools/CUzeboxEX/cuzebox` with its TCP
debug API. Source and instruction tests also use the sibling MortalKombat tools.

```sh
make check BUILD_DIR=build/candidate
python3 tools/build.py --build-dir build/clean-release --no-install
make check-release-checkpoint BUILD_DIR=build/candidate CLEAN_DIR=build/clean-release
```

The release gate verifies all 64 explicit emulator scenarios, source tests,
linked AVR models, loading, fixed assembly timing, current source/report hashes,
byte-identical independent export, and embedded single-file packaging. Historical
storage checks remain optional and require their old reference builds.
Validation certifies the stated development snapshot, not complete retail parity.
Eight additional full CPU matches use ordinary gameplay and physical menu
restarts, without forced damage. Slow SD loading and injected read retries are
checked separately from the normal loading gate.

## Remaining differences

The supplied disc is MK3, not UMK3. The UMK3 source omits move-command definitions
and expanded `ct_*2` combo tables. Kano's upball and Stryker's gun are disabled;
the gun artwork is also absent from the supplied disc. UMK3-specific combo edits
cannot all be verified from these inputs.

The CPU policy remains adapted from the sibling engine; the native AI source
is available but its full policy has not been ported. Some animation callbacks,
whooshes and other effects remain incomplete. Voice variation, two SFX audio
lanes, palettes and resolution are adaptations.
Physical Uzebox hardware and complete frame-perfect retail fidelity remain
unverified. These source-present gaps are distinct from missing UMK3 data.
