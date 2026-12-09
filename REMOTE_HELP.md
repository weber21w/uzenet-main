# Remote Help v1: safe diagnostics

UNTool v1.2 adds Tools → Request Remote Help. The person at the Uzebox explicitly
accepts sharing, sees an eight-character support code and the administrator claim,
and can press B to end the session. An authenticated server administrator uses
`/admin/support.html` to inspect startup diagnostics and live TLS timing, claim the
session, or close it. The admin dashboard links to that page.

## Scope

The MVP uses the existing saved, certificate-authenticated Room TLS socket. No
second TLS allocation, new public port, ESP firmware upgrade, reset or certificate
read is required. It uploads the bounded UZDG startup ring and adds live round-trip
measurements. Raw UART text, command arguments, passwords and key material are
not collected. No remote command execution, AT injection, flashing or file writes
are exposed. A claimed session represents ownership, not proof the admin browser
is still open. Other admins may view records; only the claimant can close a
claimed session. The user can always close it.

Help owns the Room input parser while active; game and Radio commands cannot
interleave. Closing help returns the same TLS socket to the pre-ROM protocol.
The AVR restores AT command mode on exit. If a reply is lost, it sends CLOSE;
if that remains unconfirmed, it closes only the runtime socket to prevent later
tools feeding an orphaned help parser. Saved autoconnect, WiFi and PKI are retained.
This version observes the help screen and saved startup trace, not subsequent ROMs.
A future raw UART/AT support mode needs explicit firmware support and separate
consent for command execution and any sensitive trace content.

## Protocol and identity

`uzenet-common/remote_help.h` defines opcode `0x76` and version 1. Each request is
`76 55 48 01 op len payload`; every reply is `55 48 01 status code[8]`.
BEGIN carries tool and ESP build IDs as LE32. TRACE carries one checksummed
8-byte UZDG record; POLL and CLOSE have no payload. The parser validates the exact
version, operation, size, record checksum and allowlisted numeric kinds/stages.
Each frame receives an acknowledgement. No client-supplied user ID, certificate
fingerprint or session code grants authority. Room takes identity from the
existing authenticated TLS connection and binds its own per-connection session.
The human code is a lookup label, not a credential. Anonymous TLS and legacy code
login cannot open help. Guests with valid certificate-based Room access can.

Session consent lasts 600 seconds without extension. The handler closes an idle
connection after 15 seconds; the API marks a device disconnected after 20 seconds
without a heartbeat. There is one active session per certificate, up to 720 safe
records per session and at most 1024 protocol frames. Requests are limited to
3 per certificate/hour, 6 per account/hour, 128 active sessions and 1024 new
sessions/hour globally. Records and state-change/claim/close audit entries are
purged after seven days during support requests or admin polling.

## Server installation

Build Room with `UZENET_SUPPORT_ENABLED=1` and link SQLite (the normal Makefile
enables this). Builds without the feature return an explicit unavailable reply.
Copy `remote_help.py` and `support_schema.sql` alongside API `app.py`, apply the
small support routes/import/initialization change, and install the admin HTML/JS.
Set **the same** `UZENET_SUPPORT_DB` path in Room and API, for example
`/var/lib/uzenet/support/help.sqlite3`. The API initializes the schema; both service
users must be able to write its containing directory for SQLite WAL files. Keep
this database separate from account and credential storage. Room fails closed
if the setting, database or schema is unavailable. The API defaults to a `.support`
file beside its account database for local use.

The API uses existing active-user/admin checks and CSRF protection. Claim and
close changes are transactional and audited, including competing administrator
claims. All browser output uses text nodes. Losing admin access clears displayed
session data. There are no device-facing HTTP mutation routes.

## Verification

- `uzenet-api/tests/test_remote_help.py`: actual C writer/Python reader interop,
  authorization/CSRF, exclusive claims, strict records, cursors, expiry, disconnect,
  rate/event caps, command rejection and audit.
- `uzenet-room/tests/test_remote_help.py`: actual TLS/Identity/Room daemons,
  anonymous denial, certificate binding, fragmented frames, trace validation,
  status transitions, EOF cleanup and CLOSE → existing Room ping on the same socket.
- `client-programs/UNTool/tests/remote_help_test.c`: actual ROM client with fragmented
  replies, timer wrap, consent/cancel, lost replies, in-flight ACKs and bounded cleanup.
- `uzenet-site/test_support_ui.js`: real browser with fixture API responses,
  claim/close, incremental live trace, firmware display and access-loss clearing.
- `tests/test_remote_help_emulator.py` in UNTool: actual padded ROM, helper launch,
  consent, B cancellation and return to the original main ROM.
- Standard AVR flash/SRAM and HSYNC/SPI timing gates remain required.

The physical Uzebox end-to-end session still needs a hardware test using the new
complete UN_TOOL.UZE. ISP-flashing only the main app would leave an older help
helper on the SD card and is insufficient.


## Version 2 resume protocol (UNTool v1.3)

The enabled record is 32 bytes at SPI RAM bank 1, `0xD300..0xD31F`. Reserve this
range alongside the existing config handoff (`0xC000`) and diagnostic ring
(`0xD400`). It contains magic UZRH, version, one-shot Tools-return flag, session
code, immutable server expiry, remaining runtime budget, trace cursor and CRC16.
It contains no private key or access credential. A write invalidates the signature,
writes fields/checksum, then publishes the signature. Presence-probe addresses
(stride 3989) do not overlap it. Invalid, torn and unsupported records are ignored.

BEGIN succeeds before the record is enabled. A reset during an unconfirmed initial
BEGIN therefore cannot create persistent permission. Subsequent startup reads the
record before fresh diagnostics; a real AVR restart resets the diagnostic cursor
and boots the ESP at its saved 9600 baud before reopening help. Helper handoffs
preserve the cursor. SPI RAM must stay powered; this does not persist through a
power cycle. Existing bootloader ROM selection is unchanged: auto-resume occurs
when UNTool starts, not in arbitrary games or the bootloader menu.

Protocol version 1 remains supported for existing clients. Version 2 uses the same
request layout with version byte 2. BEGIN still carries two LE32 build IDs; RESUME
(op 5) carries the existing code[8]. DETACH (op 6) has no payload and releases the
Room parser for other tools without ending consent. Replies are 19 bytes:
`55 48 02 status code[8] expires_at_LE32 remaining_LE16 echoed_op`. The operation
echo distinguishes a delayed TRACE/POLL acknowledgement from DETACH/CLOSE.
The client verifies the saved deadline never changes. Resume never sends BEGIN.

Server schema migration adds `resumable` and `generation` with safe defaults for
old sessions, inside a serialized transaction. Reopening requires the same Room
user and TLS certificate and an unexpired, non-closed resumable record. It keeps
the code, expiry, claim, events and registration count. Each successful resume
increments a connection lease; an old connection can neither close nor disconnect
the new owner. Missing, legacy, closed and expired codes never create sessions.
Disconnected resumable sessions can be claimed/ended from the admin console.

Live TLS loss leaves consent enabled and reconnects automatically using saved
setup. AT-unavailable recovery and missing-socket recovery allow bounded waits
before resetting the ESP again, so an in-progress TLS handshake is not continually
reset. Foreground idle hooks latch B/End during escape guards, AT reply waits,
SSL reply waits and the ESP reset delay; no ISR hook or extra interrupt masking
is introduced. End invalidates the RAM signature immediately, even offline. X
keeps it enabled and suppresses only the immediate return to the help screen;
normal subsequent helper returns resume automatically. The server always enforces
the original wall-clock expiry, including time spent in reset or disconnected.
If the trace cap is reached, resumption continues with link checks without trying
to create a replacement session.

New tests cover RAM record integrity and probe safety, C/Python schema migration,
same-deadline/certificate-bound resume, stale leases, offline admin closure, actual
mTLS reconnects, operation echo, client automatic retries and explicit End. Hardware
reset/SD tests still require the physical device and paired server deployment.
