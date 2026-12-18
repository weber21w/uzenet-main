# UFO Race

Four-driver UFO racing with local AI, link cable and custom-firmware Uzenet.
Three three-race Grands Prix combine three circuits and mirrored variants, with
1/3/5 laps, three AI difficulties, readiness gates and championship scoring.
Original Time Attack and Vs Ghost remain available.

Use **GRAND PRIX** for local play or **LINK → UZENET** online. The online host
chooses the event; one to four humans race, with CPUs filling empty slots.
Players joining a running race wait for results, take a CPU slot and keep its
GP points. All humans confirm readiness again after a join.
A thrusts, B brakes, Left/Right steer, START leaves a race.
See [NETWORK_NOTES.md](NETWORK_NOTES.md) for setup, controls and match flow.

## Build

Install AVR GCC/binutils, Python 3 and an Uzebox kernel tree with packrom that
supports `dependency=`. From `demos/UfoRace` in that tree:

```sh
make -C default -j4
```

From a standalone checkout, including `uzenet-main/client-programs/UfoRace`:

```sh
make -C default -j4 KERNEL_DIR=/path/to/uzebox-master/kernel
```

Set `UZEBIN_DIR=/path/to/uzebox-master/bin` if packrom is elsewhere. The binary
is `default/UfoRace.uze`; deploy only that padded `.uze`, with its appended data
payload. Release copies use the SD-compatible filename `UFORACE.UZE`.

```sh
python3 Tools/test_network.py
python3 Tools/check_rom.py default/UfoRace.uze
```

The opt-in public late-join test uses Node.js, Playwright and Chromium:

```sh
node Tools/test_public_profile8.js
```

It starts a GP with one human, connects another during race one and two more
in race two, and verifies waiting, inherited points, final times/places and
return to host setup. Inputs are ordinary controller events; SRAM is read-only.
Set `UFO_CHROMIUM` for an installed browser, `UFO_PUBLIC_LIBRARY=0` to use the
local candidate ROM, and `UFO_PUBLIC_URL` for a dedicated public test page.

Version **1.3.0 / build 2026121605** uses identity `UFORACE2`, **profile 8**
and 57600-baud custom UART-v4 firmware. It uses the existing generic 14-byte
snapshot and round-lobby commands; this release requires no new firmware
command or application admission gate. Each human owns their car; the host owns
CPUs and commits the final podium. Late joiners inherit CPU points in the next
round's configuration. See `NETWORK_NOTES.md` for protocol and test details.
Physical ESP multiplayer and whole-ROM hardware timing remain unqualified.

The minimap alternates complementary checkerboards each rendered frame. Each
pass samples 128 tiles and leaves the other pixels showing the current world;
driver markers stay solid. This cuts drawing cost and gives a translucent
appearance. Version 1.3.0 adds packed rectangles and column-font drawing to
meet the 60 Hz frame budget. The AVR stress sweep and full online GP recorded
zero missed scanout deadlines. See `Tools/RENDERER_TEST.md` for measurements
and limits; physical hardware timing remains unqualified.

For the full three-lap GP with two humans/two CPUs and two newcomers connecting
at the first results screen:

```sh
UFO_TEST_LAPS=3 UFO_INITIAL_PLAYERS=2 UFO_JOIN_BETWEEN=1 node Tools/test_public_profile8.js
```
