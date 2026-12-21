# Marble Madness for Uzebox

A six-course campaign with one player, two local players or experimental Uzenet.
Practice, Beginner, Intermediate, Silly and Ultimate use 224x160 pixels; Aerial
uses 224x140 to leave time for dense two-player scenes. All have seven HUD lines.
Intermediate has 46 composite RAM tiles, Aerial 51 and the other courses 39.
Identical Aerial composites share storage and copy before overlapping writes.
Original tile IDs fit in the unused map tail, preserving all 128 color-pair slots.
Aerial retains full-size artwork; Silly keeps its centered 8x8 NPC adaptation.

This is a development preview. Exact-ROM campaign, digital PWM audio and
network emulation qualification is recorded in `RELEASE.md` and the verification
reports. Online startup retries a not-ready saved connection within the existing
timeout; returning to the menu resets module entry state for a fresh session.
Physical Uzebox/SPI RAM, analog audio and two physical consoles on production
Uzenet still need acceptance testing. A route where both players finish Ultimate
remains unqualified. See `HARDWARE_TEST.md` for the physical check.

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
