# Qbert NES co-op on Mode 74

The AVR runs native NES gameplay and Mode 74 video. The ESP handles Uzenet.
The artwork is converted from the user-supplied NES cartridge and colored for
Uzebox. Sprite pixels are no longer reduced to half size.

## Build and deploy

```sh
bash tools/build_release.sh
```

Copy **only `mode74/QBERT.UZE`** to the SD root, keeping that exact filename.
Packrom appends the complete gameplay data, music/effects and sprite data using
`dependency=`. The standard 128 KiB SPI RAM is required. No separate runtime
files belong on the SD card. Both online players need the same cartridge and
compatible provisioned Uzenet firmware. The negotiated input lead is six to
eight fields, about 100–133 ms before network transport time.

## Graphics and camera

Qbert's ordinary poses retain their original **16×16** pixels, with **16×24**
jumping poses. Coily retains the original **16×40** poses. Side walkers and
effects retain their original wider shapes, including 17- and 24-pixel poses.
All 384 stored pose segments decode back to the converted NES source pixels.
Cubes retain their original **32×32** artwork and 24-pixel row spacing.
Original pose origins, horizontal flips, depth order and board occlusion are
preserved. Added coloring provides orange/cyan teammates, enemy-family colors,
highlights, shaded sides and nine level palettes.

The play window is **192×64 logical pixels over 64 physical scanlines**. Every
logical row is displayed once. The full-size world
scrolls in both directions instead of shrinking the artwork to fit the board.
The old Full/Compact/Short selector has been removed.

Online, the camera follows the assigned player and follows the surviving
teammate while that player is dead. Locally, the camera follows the team's
shared center. Numbered edge arrows locate teammates outside the window.
Scrolling uses eight-pixel tile steps. Two players on the same position receive
small display offsets so both original-size sprites remain distinguishable;
collision positions and gameplay are unchanged.

## Controls and gameplay

- Up/Down or Select: choose LOCAL PAIR or UZENET ONLINE.
- B on the menu: starting level 1–9.
- A or Start: begin.
- D-pad: the NES diagonal hops.
- Local: both controllers act simultaneously.
- Online: each console controls its assigned orange or cyan teammate.
- Start+Select: return to the menu. B also exits the online lobby.
- Start after a network error: retry.

Movement, enemy logic, collisions, cube rules, scoring, extra lives and round
bonuses execute translated routines from the supplied NES cartridge. The team
shares a board, score and five initial lives. A fallen player revives beside a
living teammate; a team wipe spends one life. Nine levels have four rounds each.

The original NES sound driver is converted at build time. All 69 sound requests,
priorities, overlays and loops are retained through the stock three-wave plus
noise mixer. The sound is adapted to Uzebox's sample rate rather than emulating
the NES APU cycle by cycle. Music advances during ESP reset/startup and network
buffering. Persistent high scores remain unimplemented.

## Rendering and memory

The stock Mode 74 scanout uses its normal ROM/RAM tile rows. A native compositor
builds each affected cell once, shares identical finished RAM tiles and uses
ROM tiles directly when possible. It preserves pixels without position snapping,
sprite dropping or capacity-induced flicker. The original game's invulnerability
blink remains a gameplay effect.

There are **67 moving-image tiles in 35- and 32-tile banks**. The primary bank
uses the usual 1 KiB graphics area plus 96 bytes freed by the shorter tilemap.
The other temporarily uses 1 KiB of the complete
1,377-byte game state during display. The first 256 saved bytes also provide
interrupt-safe composition scratch. Before composition, the renderer saves
the entire canonical state to SPI RAM at bank 1:C000. Main restores it before
the next simulation tick. Nothing is omitted from the saved state or checksum.
Each tile row selects its corresponding bank using stock Mode 74 descriptors.

Every 64 ticks, the complete canonical state is frozen separately at SPI bank
1:D000. Its exact consistency checksum is processed in bounded 32-byte
slices and sent asynchronously. Fresh fields also service a slice so busy
rendering cannot starve the checksum. Gameplay does not wait for the result.

The row selector, bank choices and prepared sprite cache share the region
before the 97-byte audio workspace at 0xD9F. The palette buffer remains
exclusively owned by video, so a video interrupt cannot corrupt an in-progress
composition. The main stack retains its 496-byte region. Packaging checks enforce
the boundaries and prohibit linker relaxation of the cycle-timed SPI library.

Common sprite tiles and the background/font dictionary stay in flash. The full
colored sprite set is cached at SPI bank 1:0000 from the appended cartridge
payload. A sparse table stores only legal cube-overlap transitions. There is
no per-pixel recoloring or ESP graphics rendering.

## Verification

```sh
python3 tools/nes/check.py
python3 tools/nes/check_audio.py
python3 tools/mode74/check_game_renderer.py
python3 tools/mode74/check_merge_avr.py
python3 tools/mode74/check_game.py --output verification/nes-original-size/local-release
python3 tools/mode74/check_game_stream.py
python3 tools/mode74/check_game_network.py --level 9 --moving --music-stress
python3 tools/mode74/check_game_package.py
```

The renderer sanitizer test compares complete pixels against a separate blend
reference, covers all 36 rounds and poses, checks camera modes and edge markers,
and verifies exact full-state restoration after display. The actual AVR merger
is compared with its portable C reference in 6,192 ROI/shift/mask cases. Audio
checks compare 365,178 lane/field samples with the original NES driver.

Reports and screenshots for this revision are under `verification/nes-original-size/`.
The level-nine two-console test held 60.00 Hz display and simulation for 1,200
paired fields with independent movement and original music, zero starved fields
and no catch-up bursts. All 1,377 bytes of the immutable game checkpoints match.
Peak tile use in the renderer coverage is 59 of 67 tiles. Two guest browsers
on the live service passed 17 matching checkpoints and independent cameras;
on this shared host they ran about 48.8 Hz wall-clock, with input-buffer
refills. Stable 60 Hz browser throughput is not established.
Network timing tests advance paired emulated NTSC clocks; they measure console
cycles, not host wall-clock throughput. Physical consoles, geographically
separated WAN conditions and stable 60 Hz browser throughput remain unverified.
The earlier intermittent E7 settings-negotiation timeout is not claimed fixed.

Historical experiments: [stock probe](PROBE.md),
[custom kernel/cache investigation](PROGRESS.md).
