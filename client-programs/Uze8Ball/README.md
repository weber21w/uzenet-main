# Uze8Ball

[**Download the latest UZE8BALL.UZE**](https://github.com/weber21w/uzenet-main/releases/download/uze8ball-latest/UZE8BALL.UZE)

This link stays the same. Every source push to `main` for this client builds the
ROM, runs the host/packaging/memory checks, and updates the `uze8ball-latest`
release after success. A failed or superseded build leaves the previous good
download available. Pull requests build and test an artifact without publishing.
The release's `build.json` and checksum identify the exact source commit and ROM.

**Copy only `UZE8BALL.UZE` to SD. Requires 128 KiB SPI RAM.** The padded cartridge
contains every runtime asset and its appended dependency manifest. No separate
runtime data file or source checkout is needed to play. Both online consoles
must use the same gameplay revision and race setting.

Power-r1 increases full-meter shot speed about 2.6 times while retaining soft
and medium shot strength. Uze8Ball build 8 supports crossplay with
[3dBilliards build 2](../3dBilliards/README.md). Both players must update; the
earlier physics cannot join this revision. [Validation](docs/BREAK_POWER.md).

## Build from source

All production kernel and packrom sources are included. No sibling Uzebox tree,
firmware SDK, emulator, credentials or network download is needed for the build.
On Debian/Ubuntu:

```sh
sudo apt-get install build-essential gcc-avr binutils-avr avr-libc python3-pil
cd client-programs/Uze8Ball
make
make test
```

`make` builds the SPI bitmap local/online cartridge at `default/Uze8Ball.uze`.
The frozen kernel is checked against `kernel/SHA256SUMS.txt`. Build gates reject
programs above the 60 KiB bootloader limit, an invalid SRAM/stack layout, or an
incorrect `.uze` header, program CRC, padding or embedded dependency.
The initial import rebuilds byte-for-byte to published website build 7:
`c2fb19be293d0c82d66b517da43c3e8db8c3a44a949c297340d863cf863b9bac`.

In a Git checkout, `make ci-release` also prepares `build/ci-release/` with
`UZE8BALL.UZE`, `SHA256SUMS.txt` and `build.json`. The metadata includes source and
workflow identities, compiler, ROM hash, program size and SRAM usage. See the
[automatic build workflow](../../.github/workflows/uze8ball.yml).

## Play

The title offers Local Match, Online Match, Practice, Race 1/3/5 and Instructions.
Instructions has six pages for rules, joypads, mice and practice. Use Left/Right
for pages, Y/left-click for next, B/Start/Select or right-click to return.

- Joypad: Left/Right aims, Up/Down sets power, Y shoots. A gives quarter-degree
  aim; B gives a fast sweep. Select cycles aim, spin and elevation. Start pauses.
- Mouse: move horizontally to aim and vertically for power; left-click confirms
  or shoots, right-click cycles spin/elevation, both buttons pause.
- English: Select/right-click opens SPIN. Left/right adds sidespin, up/down adds
  top/backspin. B resets spin on a joypad. Y/left-click shoots.
- Single-player sessions combine both ports. Local two-player play assigns port
  1 to P1 and port 2 to P2. SuperMouse NES buttons and mouse motion work together.
- Practice supports ball editing and exact shot retries. Right-click in the
  editor for its next/hide/clear/aim options.

Configure current UART-v4 Uzenet firmware with UNTool. Saved player names appear
in global P1/P2 order before online play; YOU marks the local seat. Both consoles
show the card and synchronize before cue placement. Names use the uppercase
font, with up to twenty display bytes and PLAYER 1/2 defaults.

## Validation and releases

The automated suite covers gameplay, collision geometry, audio, graphics,
mouse input, name metadata, retries, lockstep and the independent SPI framebuffer
oracle. Full WAN play and physical hardware qualification are separate checks;
a passing automatic build does not claim those have been repeated.

The website's [build 7](https://uzenet.us/downloads/uze8ball-build7/UZE8BALL.UZE)
is a retained versioned release; source pushes update the GitHub download above
without silently replacing the website catalog. [Instructions/name-card evidence](docs/ITERATION56_INSTRUCTIONS_AND_NAMES.md)
and [mouse/rendering evidence](docs/ITERATION55_TITLE_AND_MOUSE.md) describe the
existing emulator coverage and limitations. Optional emulator tools retain the
original development-workspace paths and require their external emulator tools;
they are not needed by `make`, `make test` or automatic builds.

The source and frozen kernel retain their original notices. See LICENSE and
kernel/COPYING. Earlier workspace notes are archived in docs/WORKSPACE_HISTORY.md.
