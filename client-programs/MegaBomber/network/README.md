# Ready-lobby UART v4 trial

The trial uses SFA2's nominal 115200-baud setting: U2X=1, UBRR=30 at
28.63636 MHz, 8N1. It requires the new Uzenet ESP8266 UART v4 firmware,
PA7/GPIO0 wiring, saved network credentials, and a compatible Room service.
The game starts at the normal saved 9600-baud setting. It uses guarded `+++`
to leave saved TLS passthrough, verifies `AT`, requests
`AT+UART_CUR=115200,8,1,0,0`, and receives the complete OK at 9600 before
switching the AVR to 115200. It verifies AT again at the new rate and resumes
the existing TLS connection with `AT+CIPSEND` before PA7 custom entry.
`UART_DEF`, credentials, CIPMODE and the saved endpoint are not changed;
reset restores the normal saved 9600 rate. No manual baud setup is required.
The browser release updates CUzeboxEX's embedded endpoint and the Room service.
Physical ESP modules require matching profile-10 firmware.

Use the same edition/build on every console. Each console contributes controller
port 1. The lobby displays joined names and READY status; press START to ready
up. Once all joined humans are ready, unused slots become CPUs. A new arrival
before starting clears ready votes. The test selects PER USUAL, three-minute
rounds, and the fixed rules in
`test_client.h`. Other maps, joins during play, and ROM handoff are outside
this trial. MIDI and EX deliberately have different compatibility tokens:
EX still consumes gameplay PRNG values for some audio choices.

Copy `build/ready-lobby/MGABMBER.UZE` or
`build/ready-lobby/MGABMB4X.UZE` to each SD card using that exact filename.
Back up the normal SD copy first. The generated files are complete bundles;
BASE and all 29 maps are rebuilt; appended assets match the existing release byte-for-byte.
The normal files under `default/` are preserved. Select UZENET on each console.
One through four humans can start; there is no requirement to fill all four seats. After a fault,
power-cycle all consoles and ESP modules before repeating the test.

The ESP applies two frames of input delay (about 33 ms at 60 simulation steps
per second). The AVR advances only on a validated RUN response with all four
delayed pads, including its own delayed pad. Missing input stalls simulation;
video and audio interrupts continue. There is no prediction or rollback.
START and EXCHANGE use deferred replies. Retries retain the same transaction
tag and sampled pad, so they cannot advance an extra simulation step.

Setup, completed loading, and match completion have barriers. Periodic
checksums cover the logical arena, players, bombs, PRNG, round timer, pads,
score and falling-block state. A peer or checksum error stops play instead
of falling back to an independent local simulation. The test leaves normal
network pause disabled. All players dismiss their own result screen; the
next load barrier waits for the slower console.

The displayed numeric error is the ESP error code when available; local
errors are 241 (RX overflow), 242 (entry/transport failure), 243 (request
state), 244 (timeout), 246 (START layout), 247 (unsupported handoff),
248 (RUN layout), 249 (barrier layout), and 250 (AT/baud/passthrough startup).
Error 245 is an unexpected status.

Build and validate from WSL at the project root:

```sh
python3 tools/test_network_client.py --firmware /mnt/c/uzenet-master/custom-firmware
python3 tools/build_network_speed.py
python3 tools/test_emulator_hints.py build/network-speed/midi/MGABMBER.UZE build/network-speed/ex/MGABMB4X.UZE
```

The full builder rebuilds all 30 records for both editions and writes
`build/network-speed/footprint.json`. Only MAP0 enables the networking trial.
The build-3 release in `build/ready-lobby/` replaces MAP0 in the verified
build-2 bundles using `tools/build_ready_lobby.py`, preserving every other
record and the asset tail. It follows fresh MIDI and EX MAP0 builds.
The older `build_network_test.py` is a MAP0-only development/footprint tool;
it retains BASE and other maps from `default/`, so it must not package this release.
Direct builds use `make ADPCM=0 MAP=0 MB_NET_TEST=1 single` (or ADPCM=1),
after `clean-map` when changing options. Normal builds default to MB_NET_TEST=0.

The reported deltas are for the integrated, fixed-stage trial. MIDI previously
compiled networking out, so its delta includes UART, transport and game glue.
EX already had UART and the old client; its delta reflects replacing that
client and simplifying setup, not the standalone size of the new transport.
No AI-removal build flag was used. Static SRAM figures exclude runtime stack.

Software validation covers the actual game client policy against a modeled
UART/ESP for all four seat assignments (600 frames each), two-frame delayed pads,
CRC loss, retries, delayed replies, tag wrap, barriers and peer error handling.
Startup tests enforce matching AVR/ESP baud on every modeled byte, the old-rate
acknowledgement, escape guards, temporary-only configuration and passthrough
restoration. Missing baud acknowledgement stops before custom-mode entry;
both saved passthrough and initial AT command mode are exercised.
Separate tests exercise the actual ESP endpoint/services and transport.
AVR instruction simulation checked 819,113 transport/reference comparisons.
Assembly path checks preserve MIDI sync edges, add exactly 64 cycles after
the sample, retain the 62-cycle half-line slot, and preserve EX SPI timing.
The firmware suites use simulated networking; this is not a four-console
hardware or whole-game emulation result. Peak stack use remains unmeasured.

For the hardware run, first check stable picture/audio, identical block
layouts, and all four controllers moving the correct players. Then repeatedly
place/kick bombs, play through a round and rematch, and note any stalls or
NETWORK STOPPED error code. Test MIDI/MIDI and EX/EX separately.

The published roster trial uses `MB4MIDI0` for MIDI and `MB4ADPC0` for EX,
build 3, isolated from builds 1–2 and earlier `MBTEST01`/`MBTEST04` trials. Late admission and
CPU replacement are not enabled yet. All participants need the same edition
of the new build. This requires ready-lockstep profile 10 in Room and the ESP
endpoint; the browser CUzeboxEX endpoint is updated with the release.

Before each round, the game displays P1 through P4 and their ESP-provided
names for two seconds. It reuses the cached SPI GUI font and one 14-byte stack
buffer, truncates names to 13 characters, uppercases ASCII, and substitutes
spaces for unsupported characters. An empty/unavailable name shows PLAYER;
unclaimed seats show CPU when admission is implemented. Metadata WAIT is
bounded to about two seconds per name and does not fail the session. Transport
failures still stop play. Loading restores gameplay RAM tiles afterward.
The waiting lobby also refreshes names and READY/WAIT status; missing names
use PLAYER temporarily and are retried without blocking lobby input. Browser
CUzeboxEX supplies the signed-in or guest display name to its firmware profile.

Published 2026-10-24 as explicitly experimental four-player tests:
- MIDI: https://uzenet.us/api/roms/20/download (`MGABMBER.UZE`)
- EX: https://uzenet.us/api/roms/21/download (`MGABMB4X.UZE`)

Build 3 download hashes are recorded in `build/ready-lobby/footprint.json`.
Publication uses the server's audited AccountStore API and retains a database
backup in its dated release folder. Build 3 also requires the matching Room,
browser gateway and CUzeboxEX endpoint update; physical ESP modules need matching
firmware before they can use this build.

## Emulator loading hints

Supported cuzeBOX builds can accelerate cold startup, SD asset loading and
bootloader flashing through the standard `EmulatorHint(EMU_HINT_SPEED, ...)`
markers. Every ROM restores normal speed at entry, before menus and network
waits; returning load failures also restore normal speed. The direct bootloader
handoff preserves the request until the destination ROM starts.

Each marker uses 10 flash bytes and two AVR cycles, with no SRAM allocation.
Hardware simply jumps over the marker data. Gameplay timing, SD settings and
the 36 RAM tiles are unchanged. No speedup factor has been measured.

## Remaining implementation

The firmware tree now has an isolated admission coordinator in
`src/un_round.c`, with sanitizer tests for 5,000 four-seat round transitions,
simultaneous admission, retries, admission cutoff, load agreement and faults.
It is not yet wired into Room/ESP or the cartridge. The test bundles above
support one through four humans at initial startup, with CPUs filling unused slots.

This is the initial ready-lobby MAP0 milestone, not the completed late-join client.
The next milestone must add a distinct opt-in Room/ESP lockstep profile that:

- Starts with one human and deterministic CPU seats, while retaining four slots.
- Reserves newcomers as pending without changing the current round's inputs.
- Commits admission only after every active console reaches the same completed
  round boundary; ordinary load barriers must not admit players.
- Publishes one epoch-scoped round descriptor (map, rules, seed, scores, human
  ownership), preserves inherited CPU-seat scores, and resets delayed inputs.
- Requires every admitted console to acknowledge loading before another RUN.
- Rejects stale epoch traffic and handles retries without admitting twice.
- Keeps a missing active participant as a coordinated session failure.

The current snapshot-lobby profile 8 is not a lockstep input session, and the
profile 9 drop-in implementation is a one-time two-seat admission. Neither
should be enabled by merely changing the seat count. Generalized round admission
needs firmware/Room tests before wiring it into MegaBomber. Child-ROM handoff
then needs a resumable UART/session contract and per-map flash/stack validation.

## RAM tiles and UART budget

Both editions retain 36 RAM tiles (2,304 pixel bytes). Networking does not
reserve or remove tiles. Moving the trial from two to four humans adds no
static SRAM. Current MAP0 totals leave 265 MIDI / 264 EX bytes before stack;
these are not measured runtime stack margins.

A one-local-pad EXCHANGE sends 7 framed bytes and receives 10 framed bytes
for four one-byte pads, before byte escaping. At 8N1 that is 170 bit times:
1.48 ms at 115200, 2.95 ms at 57600, 4.43 ms at 38400, or 17.71 ms at 9600.
These are request/reply serialization times, excluding scheduling, network
waiting, periodic checks, escaping and retries. 9600 cannot sustain this
60-step-per-second blocking exchange. 57600 is a plausible experiment but
has not been built or hardware tested. Lower baud alone does not reduce the
fixed scanline UART service code or allocated UART rings. The game continues
to negotiate temporarily from the module's saved 9600 to 115200.
