# 3dBilliards

Published on Uzenet as **[3dBilliards](https://uzenet.us/roms.html#3dbilliards)**.
[**Download the current 3DBILLRD.UZE**](https://uzenet.us/api/roms/45/download).
This stable catalog link points to the current 3D release; Uze8Ball keeps its
own listing. Build 4 adds full-circle rotation and a live title demo.
[Download the latest successful source build](https://github.com/weber21w/uzenet-main/releases/download/3dbilliards-latest/3DBILLRD.UZE).
[Source](https://github.com/weber21w/uzenet-main/tree/main/client-programs/3dBilliards).

The local source adds manual camera controls and stronger table depth.
Hold **R + Left/Right**, or **right-drag a mouse**, to move the view.
**R + Up** / right-drag up centers it; **R + Down** / right-drag down restores
automatic following. [Controls and validation](docs/MANUAL_VIEW.md).
These camera controls are included in published build 3.

The current local optimization preview adds an AVR assembly row decoder,
expanded shot backgrounds and steadier camera timing. [Measurements and implementation](docs/RENDERER_OPTIMIZATION.md).

Build 4 adds a **full 360-degree camera** with 64 yaw steps.
Hold **R + Left/Right**, or **right-drag a mouse**, to rotate through every side.
The title demo orbits automatically. [Controls and validation](docs/ORBIT_360.md).

Build 4 adds a **live title demo**: the real physics engine
replays a winning six-shot rack while the camera sweeps around the table.
[Attract-demo behavior and validation](docs/TITLE_DEMO.md).

The local preview also includes a table-first animated title: large logo,
full rack and table, an idle camera sweep and one compact menu selection.
[Title presentation](docs/TITLE_SHOWCASE.md).

A separate flat-shaded perspective experiment forked from **Uze8Ball build 7**.
The higher fixed camera, round shaded balls and table are rendered into double-buffered
192×136 SPI RAM bitmaps. The original game remains a separate project.

Copy only **`3DBILLRD.UZE`** from the download link to SD. Requires **128 KiB SPI RAM**.
Local source builds produce the stronger-break and camera preview in `default/3dBilliards.uze`.
The padded cartridge contains its complete runtime content and appended
`packrom dependency=` manifest. No separate runtime data file is needed.

## Build

The frozen kernel and packrom source are included. With Debian/Ubuntu tools:

```sh
sudo apt-get install build-essential gcc-avr binutils-avr avr-libc python3-pil
make -j2
make host-tests
```

Production baseline compiler: avr-gcc 5.4.0. `make test` builds the production
local/online cartridge and runs the gameplay, networking, renderer, packaging
and memory checks. Main source pushes to this repository's GitHub remote will
build/test a `.uze` and update its own `3dbilliards-latest` release through the
included workflow. The release asset is `3DBILLRD.UZE` in `weber21w/uzenet-main`.
The separate Uzenet release is linked above.

## Shared gameplay and crossplay

The current local source includes a coordinated **power-r1** gameplay update
with Uze8Ball. Full-meter shots launch about 2.6 times faster; powers through
208/250 retain their original launch speed. Both renderers use the same
fixed-point physics, input, rules and Uzenet transport. The renderer projects
logical coordinates without changing shot direction or ball state.
Joypads, Hyperkin mice and SuperMouse input retain their original behavior,
including two local mouse players, title Instructions, English and called eight.

The room remains `UZE8BALL`. `shared-core.json` pins the coordinated gameplay
sources, production flags and compatibility ID **`0x9f9e1acd`**. Use the
**matching power-r1 versions of both games** and the same race setting for
crossplay. Published build 7 (2D) and build 1 (3D) use the earlier physics;
they cannot join this revised simulation. The packaging step verifies the
shared sources and profile before reusing the new compatibility ID.

[Power revision and validation](docs/BREAK_POWER.md). The original import was
`weber21w/uzenet-main@86c8756d94a558788f5808fd64f0195743cce481`,
`client-programs/Uze8Ball` (build 7). The coordinated catalog releases are Uze8Ball build 8 and 3dBilliards build 4.

## Validation and prototype limits

See `docs/FLAT3D_PROTOTYPE.md` and `docs/validation/flat3d_*` for the identified
cartridges, controller-driven AVR match and timing evidence. Local TLS tests
use the real Uzenet Room/Identity services with fresh test identities; they do
not establish a new production-WAN or physical-console qualification.

The camera has a small aiming-dependent parallax shift. Balls use small faceted silhouettes and stable stripe
caps; orientation is intentionally simplified. Cue/ghost artwork is projected
from the original overlays. Earlier `ITERATION*` documents and receipts record
the imported **2D baseline**, not new 3D validation.
