# uzenet-room

`uzenet-room` is the “meeting point” server in the UzeNet ecosystem. It terminates TCP/TLS sessions from Uzebox clients (via ESP8266 AT firmware), performs a tiny login + ROM probe, answers with an RSVP+token (proof-of-login + matchmaking hint), and then (when gameplay is requested) coordinates **UDP** gameplay transport for **lockstep** and **rollback-capable** designs.

Production builds require TLS on the TCP listener so device credentials are
never sent in plaintext. `ALLOW_PLAINTEXT=1` exists only for deterministic
loopback tests.

### Bootloader flashing and SD installation over the saved ESP tunnel

BootloaderUzenet can flash standalone ROMs or install complete files on SD
through the ESP's existing certificate-authenticated TLS connection at 9600
baud. Room receives the loader's `L`, replies `UNFS`, and follows with ESC (`1B`)
when a job is queued. The firmware stages and CRC-checks each request before
writing. FAT allocation and directory updates run on the server; the AVR
retains BL5's fixed SD/FAT/SPM interfaces. No AVR TLS, AT parsing or protocol
version is needed. Use the matching new firmware and host tools together;
earlier `UZEBOX`/`UZENET` entry words are no longer accepted. Direct `F` carries
only the executable padded to 512-byte sectors; the host validates the UZE
header, target, length and executable CRC before sending. Appended assets
always use complete-file SD installation. Header-bearing `F` tools must be updated.

Queue as the Room service account. These are alternative job modes:

```sh
# Automatic: direct flash for standalone ROMs; SD + flash for appended assets.
sudo -u uzenet uzenet-queue-boot GAME.UZE --user 42 \
  --certificate-sha256 DEVICE_PUBLIC_KEY_SHA256
# Always save the complete ROM to SD, then request flashing.
sudo -u uzenet uzenet-queue-boot GAME.UZE --user 42 \
  --certificate-sha256 DEVICE_PUBLIC_KEY_SHA256 --install
# Install a file only; return to the menu without launching a game.
sudo -u uzenet uzenet-queue-boot UZENET.UZE --user 42 \
  --certificate-sha256 DEVICE_PUBLIC_KEY_SHA256 --sd-only
```

Supply the actual numeric user ID and the device's 64-digit **public-key**
SHA256 from `device_certificates.pubkey_sha256`, rather than the whole
certificate fingerprint. The file must be readable by that account; the user
needs `room.use` and `updater.use`. Enter the bootloader while the ESP is
connected. In a checkout, use `python3 uzenet-room/queue_boot.py` instead.
A new job cannot replace a pending/active job without explicit `--replace`.

The loader page-status candidate uses a read-only raw request:
`? | visible_row:u8 | executable_crc32:u32LE`, with existing AVR plus
quoting. Room replies `= | row:u8 | crc:u32LE | tiles:u8[5]` (raw); row is
0..15 and each font tile is 0..94. Requests are six bytes before quoting;
replies are eleven bytes. Five zero tiles clear the hint.
`page_status.py` maps
retained official release headers to published builds. Ambiguous, unknown,
current or newer executables remain unmarked. The query cannot queue a job,
write SD or flash a game. Certificate authorization and `updater.use` still
apply. `UZENET_BOOT_STATUS_HELPER` overrides the helper for checkout tests.

The AVR rejects late replies by current row and cached CRC. The server formats
an approximate installation time at the right of the title, e.g. `+~25m` or
`+~ 2h`; Select starts the update directly, without a confirmation screen.
`status-fit.hex` uses 3990 bytes (106 free), `fast-fit.hex` uses 4064 bytes
(32 free), and the matched ESP grant profile uses 4094 bytes (2 free). All
retain X/Y, B/G toggle/save, icons and details. The normal `Bootloader5.hex`
keeps local controls and excludes status/update actions.

The estimate uses the latest complete `.uze` file size, including appended
assets. `UZENET_BOOT_ESTIMATE_BYTES_PER_SECOND` sets expected effective SD
installation throughput (default 50000 B/s, provisional until hardware testing).
It is capped by `UZENET_BOOT_BYTES_PER_SECOND`, whose default is still 800 B/s.
The calculation includes 519-byte SD records and a provisional one second for
final programming, based on the reported BL5 SD-flash time. Setup, FAT/network
work and card stalls can add time; no artificial delay is inserted. `~` denotes
an estimate, not a deadline. Subminute durations show
seconds (e.g. `+~ 3s`); longer times round upward to minutes, then hours/days.
Over 99 days is `+>99d`.
Invalid estimate configuration gives `+~?  ` while retaining the update hint.
Unknown/offline/unreadable releases clear the hint. Room's status helper now
takes `CRC PACING_BYTES_PER_SECOND` and returns five tiles. Explicit update
helper arguments and its full-file validation are unchanged.
Use matching AVR, ESP and Room builds: the old six-byte status response is
incompatible. No version-negotiation field was added.

SD install batches now use 519-byte records: address, one byte of run flags,
512 data bytes and the SD CRC16. The server marks the start/end of consecutive
sector runs, including every fragment and FAT phase/window boundary. The AVR
uses CMD25 for each run, retaining up to 126 sectors per network batch even
when fragmented. The existing ESP grant gate pauses UART throughout SD writes;
no additional pause command or ESP image change is required. Use the matching
AVR and updated boot helpers: old 518-byte CMD24 records are incompatible and
fail the receiver's length check before writes. The fixed BL5 bootlib API is
unchanged; game-side bootlib SD writes retain their original behavior.

**Start plays the installed SD copy; Select requests Update & Play.** The
explicit packet is `? | (0xF0 | visible_row):u8 | executable_crc32:u32LE`, with
AVR plus quoting. Rows 0x10..0xEF are invalid. Room sends ESC immediately and
checks the loader greeting before resolving the release. Zero-progress frames
keep the loader alive during lookup. Ordinary hints are cached for up to five
seconds to limit repeated helper work; explicit updates always resolve again.

A recognized older official executable selects the latest published release.
The helper validates its complete file and durably claims an **active** job
for this certificate, never a pending job. Room locks the device and verifies
the claimed directory inode before starting the installer. The SD worker
finds exactly one root `.uze` with the selected executable CRC and preserves
its existing 8.3 name, even if the published filename differs. Missing or
duplicate matches reject before writes. The complete `.uze`, including appended
assets, is installed before the ordinary SD flash/launch path starts.

Unknown/current/ambiguous releases, busy jobs and missing SD return to the
browser without card writes. Missing SPI RAM uses E2; connection/transfer errors
use the loader's existing recovery path. Interrupted interactive jobs cannot
run later on `L`; inspect the active result before any explicit retry. The UI
has no extra dialog, button legend or transfer cancel control. Both actions
save B/G, and Start wins a simultaneous press. A `+` alone never installs
anything. Explicit queued SD installations remain supported. The old fixed-address
game-to-bootloader network handoff remains removed; BL5 SD-file requests stay
compatible. Install matching Room helpers and firmware together.

The existing tunnel-5 CHECK/INSTALL messages remain for legacy tools and use
`request_install.py`; they do not expose a bootloader takeover API. A queued
job waits for the user to enter the loader normally.

`UZENET_BOOT_REQUEST_HELPER` overrides the selection helper for checkout tests;
production installs include both `request_install.py` and importable `queue_boot.py`.

SD installation creates or replaces the original 8.3 filename in the root of
an existing FAT16/FAT32 card. It preserves the entire `.uze`: the 512-byte
header, padded 60 KiB executable slot and appended assets, including files
larger than SPI RAM. `--sd-only` also accepts nonempty generic files. It does
not format cards or create directories. All SD/flash service actions need at least
128 KiB SPI RAM; direct flash works without SD. Replacement allocates a new
chain before publication, so space for both copies is required. The default
queue limit is 256 MiB per file (`UZENET_BOOT_MAX_BYTES` overrides it).

The core installer installs the queue command and Python helpers under
`/usr/local/lib/uzenet-boot`, creates `/var/lib/uzenet/boot` owned by `uzenet`,
and grants Room write access there. The legacy Room installer uses `nobody`.
Python 3 is required on the server. `UZENET_BOOT_ROOT` and the queue command's
`--root` select an alternate job directory; `UZENET_BOOT_HELPER` overrides
the worker path for development. Building source does not deploy or restart
the live service. Helpers use only the Python standard library at runtime.

Jobs live at `<root>/<uid>/<public-key-hash>/pending`; Room durably renames a
claimed job to `active` before sending. Another device on the same account
cannot consume it. Inspect `active/result`:

- `programmed`: direct flash completed and verified.
- `installed`: all SD windows completed and return-to-menu was accepted.
- `installed-program-accepted`: the file is on SD and the existing SD flash
  path was started; its final programming outcome is not reported remotely.
- `no-sd` / `invalid-card`: SD unavailable or installation planning rejected.
- `rejected`: the AVR sent NAK; a write window may have partially changed SD.
- `invalid-rom` / `requires-sd-install`: invalid input or an incompatible
  direct-flash job (the queue utility normally selects installation itself).
- `not-started` / `unknown-do-not-retry-automatically`: readiness was missing
  or completion is ambiguous. Inspect the job before any explicit new attempt.

Before SD writes, the worker saves/fsyncs `plan.json`, original metadata in
`snapshot.bin`, and exact requests in `windows/`. `progress.json` records the
inflight window, confirmed bytes, average bytes/sec and estimated seconds
remaining. It updates at window boundaries; `helper.log` records errors. An
active job never replays automatically on reconnect or restart. `--replace`
archives it and publishes a new request; it does not repair an interrupted
filesystem. A failed/ambiguous W stops the plan before any P request.

Interrupted installs require an explicitly requested complete redownload.
Resume/repair support was removed by project choice; the diagnostic plan and
no-automatic-replay behavior remain. Keep the existing data-first, directory-last
publication order so an unfinished bulk transfer normally leaves the old file
referenced. A cut during metadata writes can still require an SD filesystem
check/repair before redownloading; a file checksum does not repair FAT metadata.
The `.uze` CRC32 covers the executable only. Transfer/SD CRC16 checks do not
provide a saved checksum for the whole concatenated payload. A separate optional
dependency CRC is under discussion, not implemented. Full SD readback is absent.

Boot transfer pacing is configurable at server startup with
`UZENET_BOOT_BYTES_PER_SECOND`. It accepts a decimal value from 1 through
4294967295; unset/empty uses the existing 800-byte/sec default for 9600 UART.
Invalid values reject startup. For a fast transport with bounded TCP-to-UART
backpressure, `UZENET_BOOT_BYTES_PER_SECOND=1000000` sets a 1 MB/sec server
ceiling. The AVR does not request that rate: it and the ESP use their fixed
loading baud, currently targeted at 894886 (about 89,489 data bytes/sec with
8N1). TCP can slow the server as the ESP stops reading while its UART queue
is full. The server ceiling need not match the UART byte rate.

The pinned ESP8266 driver has a bounded 2048-byte TX ring and waits for space
instead of dropping queued output. The AT core is a binary library, so full
TLS-to-UART backpressure and physical throughput remain to be verified. TCP
does not protect an AVR that cannot service its UART: only use the fast rate
in the loading receiver and retain the request/completion gates.
The setting does not switch either UART; their coordinated transition is
still pending. This override applies to the server instance; the transport
API also stores the ceiling per transfer, without AVR wire-protocol fields.

The same pacing handles direct flash, SD installation, progress and browser
Update & Play. Writes batch about 4 ms of data, bounded between 32 and 4096
bytes: the 800-byte/sec default retains 32-byte chunks; the 1 MB/sec ceiling
uses 4000-byte chunks. This avoids a 32-microsecond sleep and TLS record per
32 bytes at that ceiling. There are no catch-up bursts after a delayed send.
Fast batches require downstream backpressure; this is a send-call bound,
not a promise about TCP packet sizes. The exclusive boot owner uses this pacer instead of Room's
ordinary 40,000-byte/sec throttle; normal game/tunnel traffic retains that
limit. The final six bytes share one send so an immediate W acknowledgment
cannot interrupt its pipelined five-byte progress frame.

A 60 KiB direct executable needs about 77 seconds of paced transmission at
the default. At the 894886-baud target, its UART airtime is about 0.69 seconds
even with a 1 MB/sec server ceiling, before other processing.
SD installation uses up to 126 sectors per window. Each W carries a pipelined
five-byte display frame (opcode 1..39 means 0..38 filled cells), followed by
two completion replies with no extra round trip. The loader shows a single
white scanline with red filling left to right after successful windows; P/F
flashing then resets and advances it per verified sector. Match the current
loader and server: transfers use BL5 CRC16/XMODEM (poly 0x1021, init zero,
no final XOR), with two-byte little-endian trailers. Older CRC32 transfer
endpoints are incompatible. SD packet CRC16 stays big-endian; `.uze` header
CRC32 validation and page-status ROM identities are unchanged. Metadata reads and
card work add time. A 1 MiB file needs at least about 22
minutes at the default rate. These are transmission estimates, not measured hardware
throughput. Speed/ETA currently appear in server progress JSON, not on screen.
The Python FAT worker talks through a bounded pipe RPC; C retains TLS/device
authorization and exclusive output. Filesystem planning/fsync uses serialized
read keepalives so the AVR's receive inactivity timer does not expire.

An AVR reset can re-enter boot mode on the same ESP socket used by a game.
Other Room writers are excluded during binary transfer. Idle ready beacons
resume after success so SD-launched or newly flashed games can identify
themselves. After NAK, Room remains quiet until the next client request;
beacons must not keep the AVR's recovery drain timer alive. Remote ROM browsing remains a separate prototype. See
`demos/BootloaderUzenet/UNFS.txt` in the Uzebox checkout for the wire contract.
Physical ESP/UART, SPI RAM and SD writing still require hardware validation.

Local tests use temporary certificates, an Identity database, a Room server
and disposable FAT disk images; they never contact the public server:

```sh
make -C uzenet-room test-boot-stream test-boot-tunnel test-boot-exclusive
```

They cover default/1-MB-sec/custom per-transfer pacing and bounded batching,
runtime configuration, all 126
W/progress chunk boundaries, real TLS/certificate authorization, device isolation, ACK
gating, corruption/lost completion, same-socket game handoff and concurrent
output exclusion. Installation tests cover >128 KiB files, appended assets,
FAT16/SDSC and FAT32/SDHC, replacement, SD-only font, progress, invalid/missing
cards and partial-write failures. Independent extraction checks the complete
file before P/X; `fsck.fat` checks resulting images (dosfstools required).

Each accepted connection has a five-second deadline to begin its TLS
ClientHello. Once a TLS record arrives, it gets a separate 30-second handshake
window so slower ESP software crypto and Wi-Fi do not exhaust the idle-socket
deadline. Handshakes run in individual client workers, so a
slow or silent connection does not block new connections. Expired handshakes
release their client slots; certificate authorization is unchanged.

### Connection and input-stream checks

From the repository root on Linux/WSL:

```sh
python3 tools/check_puzzle_input_stream_local.py --tls-only
python3 uzenet-room/test_certificate_login.py
```

The first check covers delayed and fragmented ClientHello messages, concurrent
connections, handshake expiry, rejection of plaintext, and TLS 1.2/1.3 client
certificate login. The second covers
certificate binding, authorization, legacy login, and revocation.

For paired Columns, Megatris, and Amoebax ROMs, build a separate current CUzeboxEX
with TLS enabled, then run the local test without `--tls-only`:

```sh
make -C /path/to/cuzebox-ex -j2 TSYS=linux OBD=/tmp/cuex-puzzle-obj \
  OUT="$PWD/build/puzzle-emulator" FLAG_OPENSSL=1 FLAG_HEADLESS=1 \
  FLAG_MICROUI=0 FLAG_REMOTE_ROMS=0
python3 tools/check_puzzle_input_stream_local.py
```

This requires each game's built ROM and matching ELF in its `default` directory,
plus the AVR compiler and Uzebox kernel. `CUZEBOX` can override the emulator
path. The test uses fresh temporary certificates for each game and a loopback-only Room;
it does not contact the public server. Reports are written to each game's
`default/immediate-live-test/` directory and verify both TLS client certificates,
input throughput, and continued local updates while the peer is paused.

Small games may instead use the asynchronous trusted-player TCP profile in
[`COMPACT_GAME_PROTOCOL.md`](COMPACT_GAME_PROTOCOL.md). It keeps room
selection, readiness, rematches, and event relay on the existing connection
without requiring UDP setup or lockstep buffers on the AVR.

This README is written for developers implementing:
- Uzebox-side network stubs (minimal game clients)
- The higher-level launcher / UX program **UzeSpy**
- Server-side gameplay logic (lockstep / rollback)
- Optional sidecar services (chat, matchmaking, etc.) via tunnels

---

## High-level architecture

### Two planes
1. **Control plane (TCP/TLS)**  
   Used for:
   - Login and ROM probe
   - RSVP assignment and token delivery (first response from server)
   - Match configuration / “start” message
   - Service tunnels (optional framed multiplexing)

2. **Data plane (UDP)**  
   Used for gameplay:
   - Client binds itself to RSVP via a **UDP HELLO**
   - Client sends **INPUT** datagrams every vblank (redundant)
   - Server replies with **WAIT** while missing inputs
   - Server replies with **FRAME** when a frame is complete

### Why this split?
- TCP/TLS is great for identity + setup, but not ideal for tight per-frame gameplay (latency, head-of-line blocking).
- UDP is ideal for deterministic, per-frame lockstep. It also enables rollback-style patterns cleanly.

---

## Client interface (Uzebox-side)

The minimal Uzebox client is designed to be tiny:
- No dynamic allocations
- Uses SPI RAM for TX/RX queues and scratch buffers
- Uses fixed-size `CIPSEND=` lengths (no decimal conversions)
- Uses simple matchers and a tiny +IPD parser

### Bootstrap sequence (ESP8266 AT)
Typical minimal flow:
1. Boot ESP at 9600
2. Wait for “WIFI GOT IP” (client matcher typically uses a short substring)
3. `AT+CIPMUX=1`, `AT+CIPDINFO=0`
4. `AT+CIPSTART=<ssl_id>,"SSL","host",<port>`
5. One fixed-size `AT+CIPSEND=<ssl_id>,<len>` probe payload
6. Server responds immediately with RSVP+token (first proof of login success)
7. If gameplay requested, client opens UDP and sends UDP HELLO to bind

---

## Login + probe protocol (TCP/TLS)

### Server goal
Make the client as small as possible:
- Legacy clients send the existing **8-digit device code** then probe tail
- Associated TLS-certificate clients omit those 8 bytes and start at the probe
- Server validates quickly and either:
  - Sends **RSVP_RESULT** immediately on success, or
  - Closes with **RST** on failure so the ESP notices quickly

The TLS listener requests a client certificate but does not require one, so
existing ESPs remain compatible. User-provisioned/self-signed client
certificates are authorized by the pinned SHA-256 hash of their DER
SubjectPublicKeyInfo (SPKI), not by their subject/issuer or by normal public-CA
trust. Room still enforces the certificate `notBefore`/`notAfter` interval. This
SPKI definition is shared with invite enrollment so a certificate can be
pre-associated before its first TLS connection.

### TCP receive (client → server)
There are two compatible forms immediately after TLS connect.

**Legacy / first association:**

1) Password (exactly `PASS_LEN` bytes)  
```
[pw8]
```

2) Probe tail (fixed length)  
```
[UN_CMD_ROM_IDENTIFY][rom8]
[UN_CMD_SET_AUTO_FILTER][mask_lo][mask_hi]
[UN_CMD_CHECK_RSVP][mode]
```

If the ESP presented a client certificate and `pw8` is a valid non-guest
device code, this first login binds that TLS public key to that exact device
code. Repeating the same legacy login is allowed and verifies the association.
`00000000` remains an explicit guest login and never creates a binding.

**Certificate-only after association:**

The client omits `[pw8]` entirely and starts with the same fixed probe tail:

```
[UN_CMD_ROM_IDENTIFY][rom8]
[UN_CMD_SET_AUTO_FILTER][mask_lo][mask_hi]
[UN_CMD_CHECK_RSVP][mode]
```

There is no version byte: ASCII device codes begin with `0x30..0x39`, while
`UN_CMD_ROM_IDENTIFY` is `0x20`, so Room can distinguish both forms from the
first application byte.

Where:
- `UN_CMD_ROM_IDENTIFY = 0x20`
- `UN_CMD_SET_AUTO_FILTER = 0x26`
- `UN_CMD_CHECK_RSVP = 0x35`

`mode` is a single byte. The minimal client only needs one bit:

- `PROBE_MODE_NET_WANTED` (bit 0): client intends to start gameplay now

UzeSpy and advanced clients may use additional bits for matchmaking/RSVP creation (see below).

### TCP send (server → client)
First server response **must** be:

```
[UN_EVT_RSVP_RESULT][rsvp_id][token8]
```

Where:
- `UN_EVT_RSVP_RESULT = 0x36`
- `rsvp_id` is `0` for “no RSVP / none available”
- `token8` is 8 bytes; can be all zero when `rsvp_id==0`

This packet is both:
- Login success proof (client didn’t get disconnected)
- Matchmaking “hint” used to bind UDP to the same session

### Failure behavior
For failures (bad format, timeout, identity fail):
- Server should close quickly with **RST** so the ESP detects it fast.
  - Set `SO_LINGER {on=1, linger=0}` before close.
- TCP Nagle should be disabled:
  - Set `TCP_NODELAY` on accepted sockets.

---

## RSVP model (matchmaking primitive)

RSVPs represent “a planned or active gameplay session” for a given ROM identifier.

### Typical RSVP lifecycle
- `OPEN`  
  Players can join. Slot reservation rules apply.
- `ARMED`  
  UzeSpy has scheduled a near-immediate launch and expects specific players.  
  Boot probes can detect ARMED RSVPs quickly.
- `RUNNING`  
  Gameplay is in progress; UDP lockstep begins.

### RSVP identity
An RSVP is keyed by:
- `rsvp_id` (1..255)
- `rom8[8]` (ROM identifier sent by clients)

### Slots
Slots are **stable** once assigned:
- Slots are never renumbered (important for deterministic games)
- Default policy: reject late joiners once running
- Optional future policy: allow late joiners for rollback-capable games (requires state sync)

Slots can be modeled as:
- `SLOT_OPEN`  (available pre-start)
- `SLOT_HUMAN` (reserved/occupied by a UID)
- `SLOT_CPU`   (server-provided input stream, difficulty level stored)

CPU slots are part of the design for “fill empty seats with AI.”  
Initially the server may emit 0-input for CPU slots, then later add real AI synthesis.

---

## UDP gameplay protocol

### Binding UDP to RSVP (client → server)
Client sends **UDP HELLO**:
```
[rsvp_id][token8]   // total 9 bytes
```

Server uses this to bind:
- (UDP source ip:port) ⇔ (rsvp_id, slot) for that client

### Packet header format
All UDP packets start with a 1-byte header:
```
hdr = (type << 5) | (k & 31)
type = hdr >> 5
k    = hdr & 31
```

`k` is a small nonce (1..31) included in headers. It can be used for:
- Light replay/ordering sanity checks
- Changing per-frame to discourage naive UDP injection

### UDP packet types
- `FRAME` (type=0)  
  Server → client  
  Sent only when a full frame is ready.

  Payload:
  ```
  [hdr][frame_lo][frame_hi][inputs...]
  inputs = slot_count * in_bytes
  ```

- `INPUT` (type=1)  
  Client → server  
  Sent every vblank while stalled; can also be sent at least once per sim frame.

  Payload:
  ```
  [hdr][frame_lo][frame_hi][slot][cur...][prev...]
  ```

- `WAIT` (type=2)  
  Server → client  
  Sent when the server is still missing some player inputs.

  Payload:
  ```
  [hdr][mask]
  mask bit s = 1 means “missing slot s”
  ```

- `DISCONNECT` (type=7)  
  Client → server (optional) or server → client (abort)

---

## Lockstep server behavior (default)

`uzenet-room` can include a small built-in lockstep engine:

### Core idea
- Maintain per-RSVP `frame` counter
- Maintain `run_mask` = which slots are participating
- Maintain `have_mask` = which slots have provided input for current frame
- Buffer `cur_in[slot]` for the current frame
- When all inputs are present:
  - Send a `FRAME` packet to all bound clients
  - Advance `frame++`, clear `have_mask`

### While missing inputs
- Server sends `WAIT` to all participants:
  - `mask = run_mask & ~have_mask`

### On client stall
The client stalls simulation until it receives the `FRAME` for the expected frame.
While stalled, it continues to send redundant `INPUT` (current + prev) each vblank.

This is intentionally simple and deterministic.

---

## Rollback compatibility (design notes)

Rollback-capable games typically need:
- Input history per slot for N frames
- A way to resimulate after late-arriving inputs
- (Optionally) state sync or checksums

### Minimal strategy (recommended)
- Keep UDP format exactly the same (INPUT/WAIT/FRAME).
- Implement rollback in the **game**, not in room.
- Room’s job: deliver complete per-frame input sets deterministically.

### Optional advanced strategy (future)
If you want room to assist rollback:
- Keep a circular buffer of past `FRAME` inputs on server
- Add a TCP room command or tunnel message to request:
  - state snapshots (if game provides them)
  - late join acceptance
  - resync window management

The default build should not force rollback complexity on all games.

---

## Sidecars and tunnels

Tunnels are for optional services (chat, matchmaking UX, audio relay, sideloading, etc.).
Games that don’t want tunnels can ignore them entirely.

Registered logins require `room.use`. The built-in tunnels are permission
checked before either the local dispatcher or a sidecar sees their payload:

| Tunnel | Service | Required permission |
| --- | --- | --- |
| 0 | Chat | `chat.use` |
| 1 | Radio/audio | `radio.use` |
| 2 | Gameplay | `gameplay.use` |
| 3 | Matchmaking/RSVP | `matchmaking.use` |
| 4 | Sideload/files | `sideload.use` |
| 5 | Global updater | `updater.use` |
| 6 | Lichess | `lichess.use` |

Tunnel IDs 6–15 are denied by default. SSH and external proxies must never be
assigned to a normal tunnel without adding an explicit privileged permission
check.

### Client-facing tunnel framing (TCP)
The room multiplexes “service frames” over the same TCP/TLS connection:

- Flow control bytes:
  - `0xFF` = HOLD (client requests server to stop sending)
  - `0xFE` = RESUME

- Tunnel frame format:
  ```
  [0xF?][len][payload...]
  0xF? = 0xF0 | (tunnel_id & 0x0F)
  len  = 0..255
  ```

### Service side (AF_UNIX)
Services talk to room over UNIX sockets using a framed envelope.
`uzenet-room-server.h` exposes helper prototypes like:
- `ReadTunnelFramed(...)`
- `WriteTunnelFramed(...)`

A typical pattern:
- Service connects to room (AF_UNIX)
- Service sends/receives frames tagged with:
  - `uid`
  - `tunnel_id`
  - payload

Room then forwards those to/from the client using the TCP tunnel framing above.

Sidecar connections are persistent. An idle service may block waiting for its
next framed message indefinitely. Room-to-sidecar writes are attempted with
`MSG_DONTWAIT`; a completely busy socket drops that whole message, while a
partial stream write closes the sidecar so a truncated frame cannot corrupt the
next message boundary.

After the blocking login/probe exchange completes, room switches each client
socket to nonblocking mode. This lets queued sidecar replies drain every main
loop iteration even when a Radio listener is not sending commands. Leaving the
socket on its login read timeout would otherwise limit one-way tunnel traffic
to roughly one packet per timeout, far below audio packet cadence.

---

## UzeSpy integration

UzeSpy is the UX-heavy launcher / lobby:
- Keyboard support
- Higher resolution UI
- Chat + matchmaking UX
- “Schedule a match” then reboot everyone into the chosen ROM

### Why UzeSpy exists
Most games can barely afford:
- UDP lockstep loop
- input packing
- minimal RSVP detection

They cannot afford:
- chat UI
- matchmaking UI
- slot controls
- bootloader workflows
- administrative controls

So UzeSpy runs first, then hands off to the game.

### UzeSpy scheduling flow (typical)
1. UzeSpy users agree on a game (ROM)
2. UzeSpy creates or selects an RSVP for that ROM
3. UzeSpy can:
   - set slot_count / min_players
   - reserve specific UIDs into specific slots
   - assign CPU slots + difficulty
   - ARM the RSVP for a near-immediate launch
4. UzeSpy instructs clients to reboot / bootload the chosen ROM
5. On reboot, game clients probe:
   - detect ARMED RSVP quickly
   - receive rsvp_id + token
   - bind UDP with HELLO
6. Room starts match (MATCH_START) once criteria met

### Probe mode “advanced bits”
UzeSpy can use additional bits in the `mode` byte to carry:
- requested min_players
- requested slot_count
- create_if_missing
- arm

The minimal game client build should compile without these features unless enabled.

---

## Practical build philosophy

### Minimal game client
- Only needs:
  - PASS_LEN + probe tail
  - RSVPs (receive rsvp_id + token)
  - UDP HELLO + INPUT/WAIT/FRAME
- No tunnels
- No advanced probe mode bits (only NET_WANTED)

### Advanced game client
- May enable:
  - advanced probe mode bits
  - optional tunnels
  - rollback/join-late protocols (future)

### Server
- `uzenet-room` can remain small (~1–2K LOC) while supporting:
  - RSVP matchmaking
  - UDP lockstep relay
  - tunnels for sidecars
  - UzeSpy scheduling / arming

---

## Security and robustness notes

- Disable Nagle: `TCP_NODELAY` on accepted sockets
- Fast failure visibility to ESP: `SO_LINGER {1,0}` before closing on failure
- Deadline reads during login/probe
- Optional token bucket throttling for clients
- UDP binding only via token match (HELLO uses token8)

### Regression tests

Run `make test` in this directory. In addition to the compact-protocol and
keepalive contract checks, `test_radio_tunnel_smoke.py` compiles disposable
room and deterministic Radio daemon binaries and exercises the live legacy
transport:

- login/probe and RSVP result
- an idle, persistent Radio sidecar
- tunnel 1 `Ping/PONG`
- 32 ordered station result frames plus the list terminator, drained in under
  two seconds
- favorite add/list/delete and favorite playback
- indexed playback, metadata, ADPCM audio, pause/resume, and stop

The smoke build uses a loopback TCP substitute for the private sidecar socket
because some sandboxed CI runners prohibit Unix-domain sockets. Production
builds continue to use `/run/uzenet/room.sock`.

---

## What’s “required” for lockstep today?

Minimum requirements for a lockstep game:
- Receive `MATCH_START` (slot_count, my_slot, k)
- Send UDP INPUT for `frame` while stalled
- Stall until FRAME arrives for expected frame
- Use input arrays for game simulation deterministically

That’s it.

---

## Future extension points (intentionally left open)

- Late joiners for rollback-capable games (requires state sync)
- CPU input synthesis on the server for SLOT_CPU
- Per-RSVP policy flags (start-on-min vs start-on-full, drop-soft vs abort)
- Room commands to query RSVP status from UzeSpy
- Sidecar services to manage match creation, slot assignment, moderation

---

## Quick glossary

- **RSVP**: a planned/active match session associated with a ROM id
- **ARMED**: an RSVP expected to launch imminently (UzeSpy scheduled)
- **Token8**: binds UDP HELLO to TCP session and slot reservation
- **Lockstep**: all clients simulate only when per-frame inputs are complete
- **Rollback**: resimulate past frames when late inputs arrive
- **Tunnel**: multiplexed side-channel traffic over TCP to services (chat, etc.)


The matched experimental BL6 ESP profile uses existing `LINK_PING`/`LINK_PONG`
as an ordered browser-release fence. A ping received before the boot greeting
cancels the takeover before any SD/flash frame. Claimed jobs are durably rejected
and never replayed; interactive updates cancelled before greeting do not claim
a job. Release resumes ready beacons so a game can discover Room on the same
authenticated socket. The ESP buffers early game input until this pong and
consumes preceding status replies. Pair the ESP with this server implementation;
older servers do not provide the queued-takeover cancellation or beacon restart.

`make test-tls-handshake-deadline` executes the real transport acceptor with
independent stalled and healthy clients. It demonstrates a 6.1-second TLS peer
failing under the former five-second budget and succeeding under the new
default. Idle sockets and stalled handshakes remain bounded, and certificate
verification and Identity public-key authorization are unchanged.

### Idle TLS connection lifetime (2026-11-23)

A reused client slot must clear `un_control_mode`: otherwise a previous relay
control connection suppresses a new certificate client's `!M` ready beacons.
Repeated ESP resets can then leave silent sockets occupying all 64 slots, causing
new connections to receive a reset before TLS starts.

Accepted TCP sockets use keepalive (30 seconds idle, 10-second probe interval,
three probes) and a 60-second unacknowledged-data timeout. These are transport
liveness checks; healthy application-silent certificate clients have no idle
logout deadline, and quiet control streams receive no application heartbeat.
`make test-slot-reuse test-tcp-liveness` checks actual TLS slot reuse, a healthy
65-second idle connection, and kernel socket options.

## Compact Radio TLS delivery

`UZRADIO1` clients that confirm `Link 298295/PCM128` or `Link 447443/PCM128` opt into bounded TLS
batching on tunnel 1. Room preserves each tunnel frame and its order, but can
write several complete frames as one TLS record. The maximum write is 768
bytes; sparse audio waits at most 16 ms, and status/control flushes immediately.
This amortizes ESP TLS forwarding overhead without changing the Radio codec.
Other tunnels, game clients, plain TCP and legacy Radio links retain immediate
single-frame output. A new Hello, another Link or connection-slot reuse clears
the opt-in. Backlogged batches are additionally paced from successful write
completion at28,000 framed bytes/s for298295 or40,000 for447443; delayed sends
cannot accumulate a catch-up burst. Status/control bypasses the pacing wait.

Radio tunnel1 has a separate128KiB usable queue per client. Other service
queues retain their4KiB capacity and existing scheduling. A Radio overflow
closes that peer explicitly instead of silently losing complete audio frames.
Room status exposes current queue bytes, peak and overflow count. The separate
storage adds about8MiB of server BSS across64 slots without changing client
structure layout. `make test-radio-queue test-radio-batch` checks held sends,
ordered drain, wrap, overflow, failed writes, pacing and client isolation.
