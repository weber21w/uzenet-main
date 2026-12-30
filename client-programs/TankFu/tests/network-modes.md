# Tank Fu connection modes

The Tank Fu sources are in `../src/` relative to this directory.
Both players need the updated game: its versioned framing is incompatible with
the original game's raw 28-byte messages. The emulator still supports the
original game's local Wi-Fi transport.

On Tank Fu's main menu, Left/Right selects the connection. Choose **Host Network
Game** on one unit and **Join Network Game** on the other.

| Connection | Behavior |
| --- | --- |
| Local Wi-Fi | Recover from a saved tunnel, close it, leave the previous AP, then host/join Tank Fu's AP. Enter the host's displayed game ID. |
| Link Cable | Hold the ESP8266 reset pin low, configure UART for 19200 baud, and exchange the `TANKFU` identification/version handshake. No game ID is needed. |
| Uzenet Tunnel | Use an already configured 9600-baud transparent server tunnel. Exchange the same handshake after the server pairs the peers. No AT escape is sent into this connection. |

For CUzeBox cable testing, configure the emulator's UART route as TCP Serial,
with one endpoint listening and the other connecting to the same port. The
game's connection selector does not change the emulator's host transport.
Local Wi-Fi and server tunnels use the ESP Module route. Local Wi-Fi also
requires SoftAP/LAN support enabled in both emulator instances.

Exiting or cancelling a network session resets/releases the ESP and restores
the AVR UART to 9600 baud. This starts the saved server connection while the
score/menu screen is displayed. Temporary `_CUR` configuration does not replace
the saved boot profile. The emulator now honors saved baud settings independently
of AVR normal/double-speed UART selection.

## Protocol and limits

`tankfu_link.h` contains a platform-independent protocol engine. Frames contain
the six-byte `TANKFU` identifier, version 2, message kind, both peers' 32-bit
session identifiers, a 16-bit sequence, payload when applicable, and CRC-16/CCITT
(polynomial 0x1021, initial 0xffff, checksum sent low byte first). Multi-byte
header fields use little-endian order. A four-message handshake establishes
the host/client session. Control frames are 20 bytes; game frames are 48 bytes.

Gameplay events use acknowledged, ordered delivery. Duplicates are acknowledged
without applying an event twice; a two-message receive queue applies backpressure.
Movement uses a separate replaceable channel with sequence numbers and a reliable
event boundary, so stale or reordered movement cannot undo a later event.
Position/input updates repeat every six game-loop frames to recover lost releases.
Corrupt frames resynchronize using the header and CRC. Reliable retries occur
every 30 video frames; outstanding sends and idle disconnected sessions fail
after 600 frames. Heartbeats run every 120 frames. An unpaired host can wait.
Both peers need protocol version 2; version 1 builds are incompatible.

During gameplay the host probes terrain chunks every 30 video frames. A mismatch
requests a reliable 25-byte chunk repair. One full map pass takes about 7.5 seconds
at 60 Hz. Each player also sends a nonblocking score/inventory refresh every
120 frames. Lost refreshes recover on a later pass. These repairs cover terrain,
score and inventory; they are not full-world snapshots or projectile rollback.
The host is authoritative for terrain and each player for its own score/inventory.

X cancels the pairing handshake. A lost connection releases/resets the ESP and
shows **START: RETRY / X: MENU**. Retry creates a new match rather than resuming
the interrupted one. Uzenet still requires a server that pairs transparent byte
streams; production login and matchmaking are not specified or implemented.

The level map stores two of its 16 tile types per byte, freeing 375 bytes of RAM.
The original flash map data and tile codes are unchanged. Removing `sprintf`
from Wi-Fi setup also reduces flash and stack use. The tested AVR build occupies
60,904 bytes of flash including initialized data and 3,699 bytes of static RAM,
leaving 397 bytes for the stack. The AVR build uses `-mcall-prologues` to share
function entry/exit code and stay below the application flash limit. Item-message screen coordinates are converted
to map rows before modifying the remote map.

## Validation

The optional game regression requires a separately supplied ROM and matching ELF:

```sh
python3 tests/tankfu_game_pair.py --exe /path/to/cuzebox \
  --rom /path/to/TankFu.uze --elf /path/to/TankFu.elf \
  --output _obj_/tankfu-test --packed-map --check-movement --check-exit
```

Use `--transport cable --drop-ppm 5000` to exercise cable-byte loss, or
`--transport tunnel` to use the test's paired TCP relay. For Local followed by
Uzenet in the same ROM run, add `--saved-tunnel --switch-to-tunnel` to the default
Local test. `--unthrottled` runs faster; omit it to test normal speed.

The regression supports `--check-repair` to corrupt terrain and a remote score
and verify their recovery, and `--check-disconnect` for cable disconnect detection,
ESP release, retry and a second game. Screenshot checks inspect stored terrain
and HUD pixels rather than depending on a preview. Repeat the command with a fresh
`--output` directory for repeatable stress runs. For a normal-speed impaired cable:

```sh
python3 tests/tankfu_game_pair.py --exe /path/to/cuzebox \
  --rom /path/to/TankFu.uze --elf /path/to/TankFu.elf \
  --output _obj_/tankfu-stress --packed-map --transport cable \
  --check-movement --check-repair --check-exit \
  --drop-ppm 5000 --noise-ppm 1000 --latency-ms 5 --jitter-ms 2
```

The portable protocol test can be run with:

```sh
cc -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined \
  -I/path/to/tankfu/src tests/tankfu_link_protocol_test.c \
  -o /tmp/tankfu-link-test
/tmp/tankfu-link-test
```

It covers lost ACKs, duplicates, out-of-order messages, corruption, partial
frames, receive-queue backpressure, stale sessions, and bounded failure.
The emulator's ESP AT and serial regression suites also pass.

Physical ESP8266 hardware, physical cables, production Uzenet matchmaking, and
live SSL negotiation have not been validated. The earlier missing-terrain/HUD
report was based on image previews: inspection of both old and new screenshot
files found the expected pixels. That report is not evidence of a renderer fault;
the regression now checks those stored pixel regions directly.


## Validated outputs (2026-10-15)

Windows and Linux emulator builds passed the live UART hint/profile regression.
Linux gameplay passed movement, terrain/score repair, disconnect timeout, retry,
exit cleanup, and Local Wi-Fi to saved Uzenet tunnel switching. The final Windows
UZE run passed host/join, pixel checks, pause/resume, repairs, movement and exit
with 134 deliberately dropped bytes, 1000-ppm noise, 5-ms latency and 2-ms jitter.
The protocol test passed AddressSanitizer/UndefinedBehaviorSanitizer; ESP AT and
serial suites passed, and the source audit reported zero findings.

