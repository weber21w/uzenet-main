# Marble Madness campaign candidate

A six-course Uzebox campaign with one player, two local players, or two Uzenet
consoles. The display is 224 by 160 pixels, including seven HUD lines. It uses
46 composite RAM tiles in Intermediate, 51 in Aerial and 39 in the other courses, native course physics and actor controllers, and the
original music/effect sequencer through a four-channel Uzebox synthesizer.
Silly's NPC art is adapted to centered 8 by 8 sprites to fit the tile budget.

This is a release candidate. Hardware and live Uzenet qualification are pending.
Qualification reports identify their exact ROM hash and distinguish controller
races from injected encounter/terminal fixtures. Do not interpret a successful
build or an injected course transition as a completed controller campaign.

## Build and install

Requires Python 3.10+, AVR GCC/binutils, avr-libc, a host C++ compiler and Make.
Artwork, data and the required kernel sources are included; no SDK checkout,
original NES ROM, Python packages or network access is needed to build.

```
make verify
```

Copy **only `build/MarbleMadness.uze`** to the SD-card root and keep that filename.
The single padded UZE includes its primary manager, six gameplay applications
and all assets through packrom's `dependency=` support. Intermediate DAT files
and internal UZEs are build products, never additional runtime SD files.

Requires Bootloader 5.0.06 or later and 128 KiB SPI RAM. Local multiplayer needs
two controllers. Uzenet needs a provisioned module with compatible UART-v4
firmware and another console using exactly the same build. Course changes
show Bootloader 5's programming screen before the next get-ready cue.

## Controls

- On the menu, Up/Down chooses 1 PLAYER, 2 PLAYERS or UZENET; A or Start confirms.
- The D-pad rolls your marble; A boosts. Start pauses or resumes during play.
- Local results: release and press player one's Start to continue or restart.
- Uzenet results: release and press A to continue; both consoles change courses
  only after their shared checkpoint is confirmed.
- Local Start+Select returns to the menu for a fresh campaign.
- Uzenet Start+Select leaves the session. B cancels while connecting or on an
  online error screen. After the menu returns, Uzenet can be selected again.
- A timed-out seat stays out until the campaign resets.

The two timer pairs belong to blue and red. Solo play hides the red timer.
Get-ready, course, finish, game-over and ending music are connected. Native
wall/fall/landing, shatter, transport, contact and actor sound intents feed the
four effect queues. Loading and session exit stop the old voices.

Uzenet uses strict input grants: both consoles simulate the same returned
inputs, including their own delayed input. Network waits can repeat a picture;
they do not run unconfirmed local physics. Course handoffs preserve scores,
clocks, survival and native RNG in a checked SPI record and resume the existing
session behind a two-peer loading barrier. Hardware checks are in
`HARDWARE_TEST.md`.
