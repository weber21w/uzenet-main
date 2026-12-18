# Reversi Room adapter (version 7)

Enable `adapter.py --room-socket PATH --reversi`, preserving other game flags.
No separate HTTP server is needed. Tables live in this adapter process and
reset with it. These local tables do not contact public FujiNet services.
Build 2 optionally translates the later Atari lobby TCP protocol; see below.

The browser bridge accepts `reversi-v1` with gameplay permission. The website
selects it using catalog Room ID or embedded ROM identity `FNREVRS1`.
Deployment requires the adapter, browser bridge and website changes.

## Protocol

Room envelope: authenticated user ID uint16 big endian, tunnel uint8 (8),
length uint16 big endian. UART frame: `F8 length payload`.
Request: `07 sequence seat command table argument revision`.
Seats 0..3 are scoped by user ID; table is 0..15 locally, or 16 for Atari TCP.

| Command | Action |
| --- | --- |
| 1 | Join/read state |
| 2 | Place at argument square 0..63, row-major from top left |
| 3 | Request rematch |
| 5 | Leave |

Placement requires the correct turn, matching revision and at least one capture.
The server flips all bracketed lines, automatically passes a player without
moves, and scores when neither side can play. Rematch also requires the current
revision, and both players must agree.

Reply: `07 sequence seat status offsetLE16 totalLE16 data`.
Offset is 0. Status 0 succeeds; 1 means rejected/unavailable/rate-limited.
Leave/errors have no data; state is 82 bytes:

| Offset | Field |
| --- | --- |
| 0 | Phase: 0 waiting, 1 playing, 2 finished |
| 1 | Local color: 1 black, 2 white |
| 2 | Current turn: 1 black, 2 white |
| 3 | Result: 0 none, 1 black wins, 2 white wins, 3 draw, 4 opponent left |
| 4 | Revision modulo 256; changes on start/move/departure |
| 5 | Rematch-request bits: black bit 0, white bit 1 |
| 6 | Occupied-seat bits |
| 7 | Automatically passed color, or 0; persists until next move |
| 8 | Board[64]: 0 empty, 1 black, 2 white |
| 72 | Legal-move mask[8], one byte/row, bit 0 is left column |
| 80 | Black disc count |
| 81 | White disc count |

Hints are returned only to the current player. Clients validate full snapshots
and do not retry uncertain placements; Start refreshes after an error.
The adapter bounds tables to 16 and cached identities to 128, requires 200ms
request spacing and expires seats after 60s without requests. The most recent
identical request returns its cached response. An identity occupies at most
one table. Departed matches require the survivor to leave before reuse.

## Validation

```sh
python3 fujinet/integration/test_reversi.py
```

Includes 60 complete games against an independent capture detector, pass/draw
coverage, rejected moves, rematches and expiry.

```powershell
python fujinet/integration/test_reversi_rom.py --emulator C:/cuzebox-dev-green-led/cuzebox-ex-main/cuzebox.exe
```

This drives two actual ROMs through a game, checks final boards/results, then
rematches and leaves/rejoins. Local UART bridges substitute for authenticated
Room connections. Logs/screenshots are under `build/fujinet/reversi/emulator/`.
Run `python -m unittest test_reversi_gateway` from `uzenet-browser/` for browser
filter checks. Hardware and production browser tests remain outstanding.

## Atari lobby-server compatibility (build 2)

Configure the destination explicitly:

```sh
python3 fujinet/integration/adapter.py --room-socket PATH --reversi --reversi-server apps.irata.online:1025
```

Preserve other game flags. The CLI destination is administrator-controlled;
ROM requests cannot choose arbitrary hosts. The FujiNet lobby currently lists
TCP://apps.irata.online:1025/ and the disk
TNFS://apps.irata.online/Atari_8-bit/Games/Reversi.atr. This is distinct from the
older direct-connect source in fujinet-apps. Only selecting table 17 opens a
connection. At most two translated clients connect concurrently. Do not register
new public lobby entries or run automated games on public servers by default.

The disk contains REVERSI.LST, used to verify the protocol:

- Receive one raw role byte: 1 black, 0 white.
- Exchange names of at most eight bytes terminated by ATASCII EOL (0x9b).
- Exchange decimal x,y,trigger records with the same terminator.
- Grid coordinates are x=22+5*column and y=5+4*row.
- Trigger 0 places, 1 hovers, 2 requests a pass, 3 considers resignation,
  4 cancels resignation, 5 resigns/disconnects.
- Initial black discs are D4/E5, white E4/D5; black starts.

The bridge validates moves and mirrors the board while preserving TCP event
order. It automatically transmits a pass when the Uzebox side has no legal
move, and accepts the Atari's pass only when legal. Cursor/consider/cancel
records do not modify the board. Fragmented and coalesced TCP records are
supported. Buffers, record length, connection count and handshakes are bounded.
Disconnects become an opponent-left screen; uncertain placements are not retried.

Rematches have no wire handshake: both users must choose another game. The
bridge waits for the Uzebox A command and retains bounded early peer input.
The stock Atari listing only ends automatically on a full board; a terminal
position with empty squares requires leaving/reconnecting on that client.
This bridge does not change or fix the Atari program.

Evidence retrieved 2026-10-24 UTC:
- ATR SHA256: 840366b0030adc4cfd7ace23a03efaf5490581c4a39ba5b724ffbc28ec4c4eb1
- REVERSI.LST SHA256: c21e944e0876dc68561bf07354a09844e9ba2f820202f1591fea3b46051f087a
- Listing lines 571, 601-621, 855, 1560-1699, 2100-2140, 3100-3120.

Compatibility checks:

```sh
python3 -m unittest discover -s fujinet/integration -p test_reversi_tcp.py
```

```powershell
python fujinet/integration/test_reversi_atari_rom.py --emulator C:/cuzebox-dev-green-led/cuzebox-ex-main/cuzebox.exe
```

The latter plays the actual ROM against an independent scripted Atari-wire
peer through a local relay, compares final boards, and tests rematch/leave.
It does not run an Atari emulator. The public role/name handshake was checked
once with two short-lived test connections, without a public gameplay test.
Physical Atari gameplay remains to be verified. Not deployed to uzenet.us.

## Original Atari client in Altirra

On Windows, use Altirra with the FujiNet-PC Launcher bundle:
https://github.com/a8jan/fujinet-pc-launcher/blob/master/Install.md

Use a dedicated FujiNet-PC SD directory for this test. The helper writes
the lobby's player-name and server-address AppKeys there; do not point it
at a personal FujiNet SD directory. It leaves the original ATR unchanged.

```powershell
python fujinet/integration/run_reversi_atari.py --emulator C:/cuzebox-dev-green-led/cuzebox-ex-main/cuzebox.exe --fujinet-sd C:/uzenet-master/build/fujinet/atari-tools/fujinet/fujinet-pc/SD
```

Start FujiNet-PC Launcher. In Altirra, add its bundled `netsio.atdevice`
under System -> Configure System -> Peripherals -> Devices -> Custom device.
Disable fast boot acceleration and enable BASIC. For this local test, mount
the original `build/fujinet/reversi/Reversi.atr` as Altirra D1; disable
FujiNet's boot/config disk to prevent two D1 devices. NetSIO still supplies
the FujiNet AppKey and network devices. Alternatively mount the ATR through
FujiNet and detach Altirra's D1.

Start the helper before booting Atari Reversi: each run writes a fresh local
relay endpoint. Select FUJINET SERVER (ATARI) in the Uzebox ROM and press A.
The helper bypasses UzeNet authentication locally and is not a production
server. Both TCP listeners bind only to loopback. Close CUzeboxEX or press
Ctrl+C to stop. Restart the helper and reboot the Atari client after a
disconnect; coordinated in-game rematches use the same connection.

Verification checklist: opening board and player colors; legal flips in
both directions; forced pass; resignation/disconnect; scores on a full
board; coordinated rematch. The scripted-peer test above does not satisfy
this real-client checklist.

### WSL Fujisan trial (2026-10-24)

Fujisan 2.0.5 Linux x64 and its bundled FujiNet-PC booted the original
Reversi ATR in WSL2 Ubuntu with WSLg. The Atari and CUzeboxEX joined the
same local relay: Atari was black, Uzebox white, and names and the opening
board appeared correctly. A complete match was **not** verified. During
input testing, repeated `Unexpected command frame at state 2 - recovering
NetSIO` messages appeared and input did not reliably reach gameplay.
Investigate the Fujisan/NetSIO test environment before attributing that
stall to the Room translator. The earlier scripted-peer tests remain
separate evidence.

The current ROM's selector had regressed to 16 tables; restoring the
17-entry wrap makes the existing Atari entry reachable again. The local
ROM was rebuilt, without deploying it.

The working WSL distribution is Ubuntu 20.04. Despite the portable README's
glibc 2.31 claim, this Fujisan package requires glibc 2.35-era libraries.
For this trial, the package and isolated Ubuntu Jammy runtime libraries
were staged in `/dev/shm/uzenet-fujisan` because the Windows host disk was
nearly full. This is temporary RAM storage, not a permanent installation.
The system's libc was not replaced. A WSL shutdown discards this setup.
After host disk space became available, the working package and runtime
were copied to `/home/datastream/.local/opt/fujisan-uzenet-2.0.5` and their
private ELF paths updated. This installed copy survives WSL shutdown.
Run `fujinet/integration/start-fujisan-wsl.ps1` from Windows to launch it
with its bundled FujiNet-PC. Close Fujisan to stop both. This launcher is
specific to this test machine; it is not a general installer. Before another
local match, regenerate the test AppKeys for the new relay in this installed
copy's `fujisan-portable/bin/fujinet-pc/SD` directory.
The separate Ubuntu-22.04 distribution could not start due to filesystem
I/O errors; it was not repaired or reset.

Runtime packages used: libc6, libstdc++6, libgcc-s1, libdecor-0-0,
libwayland-client0, libwayland-cursor0, libwayland-egl1, libwayland-server0,
libffi8, libssl3 and patchelf. The private executable copies were patched
to use the isolated interpreter and library directories. Invoking the
dynamic loader directly confused Qt's executable-relative resource lookup;
patching the private ELF interpreter resolved startup. Set QT_PLUGIN_PATH
to the bundled plugins and include both runtime library directories plus
the bundled lib directory in LD_LIBRARY_PATH.

Use `emulator/tcpServerEnabled=true`, `emulator/tcpServerPort=6502`, Altirra
OS/BASIC enabled, and `media/netSIOEnabled=true` in the isolated Fujisan
settings and active profile. FujiNet-PC uses NetSIO UDP port 9997. Disable
its config boot disk, assign the ATR on SD to D1, then explicitly mount it
with `/mount?mountall=1` before cold booting Atari. At the instruction
prompt, send `N` alone (it uses GET, not line input).

Local evidence is under `build/fujinet/reversi`: `atari-live.png` shows the
original Atari opening board and peer names; `fujisan-test-tail.log` records
the unresolved NetSIO errors. No public game room was used for this trial.
