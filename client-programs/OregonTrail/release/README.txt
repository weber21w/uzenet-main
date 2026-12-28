The Oregon Trail for Uzebox — Pass93, build2026122703

# The Oregon Trail for Uzebox

[Download OREGON85.UZE](https://github.com/weber21w/uzenet-main/releases/download/oregontrail-latest/OREGON85.UZE)

Copy **only OREGON85.UZE** to the SD card root and keep that filename. The padded
file contains all game programs and runtime assets through packrom dependency=.
Requires128 KiB SPI RAM. Hunting, rest, trading, information and ordinary menus
remain resident; they never reflash the MCU.

Keyboard and joypad work together. Follow the original menu prompts; Up/Down
selects and Start confirms, B/Escape backs out. Hunting uses Return to start/stop
walking, Space to fire, arrows to turn, and I/O/P/K/semicolon/comma/period/slash
for direct aiming. Control-P pauses; two Escapes exit. Joypad direction/A/Start/B
provide additional controls. Options controls sound and optional Uzenet (default
on); without an already configured connected module the game stays playable.
Online encounters and mutually confirmed trading use the separately installed
Oregon sidecar in `uzebox/demos/OregonTrail/server/`. The production Oregon sidecar is active on uzenet.us, with durable trade
storage. The browser game catalog also lists OREGON85 (entry54, build2026122703).

## Verification

The supplied original TAS route reaches Oregon on July9,1848 with1798 points.
Pass89 checks nine rare river histories,126 menu states and1808 animation RNG
steps. Pass90 checks7500 original hunting ticks in the actual packed AVR plus
repeated resident hunts, pause/resume and mixed controls. Hunting/raft rendering
and real-time input/seed-clock phase are documented platform adaptations;
physical hardware and every possible gameplay history are not certified.
See [release validation](release/validation.json) and the source's
[Pass90 notes](uzebox/demos/OregonTrail/PASS90_HUNTING.txt).

Pass92 added the original hunting instruction page and rifle, keeps crossing
pictures behind wrapped river results, shows full score quantities/descriptions/
cash, and fixes the store's last-row overlap. Its scoped reports cover the
menu tour, four river histories, all occupation score/save paths, repeated
resident hunting and latest-emulator chapter/hint behavior.

Pass93 restores all eleven static information pages byte-for-byte, including
wrapping, spacing and color swatches. The final score now shows base points,
then doubles/triples them after a separate acknowledgment for carpenters/farmers.
Original arithmetic, final save/rating, resident operation and the single-file
release are preserved. See the current release validation for scoped evidence.

## Build

The `uzebox/` layout preserves the verified relative kernel/video-mode paths.
Install GNU make, a C/C++ compiler, gcc-avr, binutils-avr, avr-libc and Python3
with Pillow. Run `make` here to regenerate assets, run native preflight, build
all programs and compare the result with the published ROM. `make test` runs
preflight; `make verify` checks the ready-to-use single-file release.
Tests and original captures are development inputs, never SD-card companions.
Optional original-emulator capture regeneration additionally needs the named
external firmware/emulator inputs documented in the source; normal builds use
the included reference data and stored fixtures.

## Attribution

Original game/data/art: MECC. Uzebox port: Lee Weber's development project.
Uzebox kernel and packrom retain their upstream copyright/license notices;
GNU GPLv3 text is included with those components. Original MECC assets remain
separately attributed; no new blanket license is assigned to them here.

ROM SHA256: cec7309ddf150c154451d735462ae70046a0e709f0446ba737846a1fd7b4deb1
