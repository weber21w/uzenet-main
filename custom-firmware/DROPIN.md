# Two-seat drop-in lockstep

This opt-in profile starts with the first console alone and admits a second
console at a frozen application boundary. Existing profiles 6, 7 and 8 keep
their behavior. Both the ESP firmware and Room server need this extension.
Nothing is deployed or flashed by the game build.

START uses one local seat, two total seats and `UR_DROPIN | width`, with
game-selected width 1..4 (`0x11` through `0x14`),
with optional UART `UE_DEFER` (`0x40`). Room issues profile 9 tickets. Tickets
describe the capacity mask 3; authenticated rosters describe active/pending
membership. The first seat starts with active mask 1. A newcomer stays pending
until the host reaches its next EXCHANGE boundary. Solo RUN replies include a
a zero-filled second seat of the selected width, so cartridge input decoding
keeps a fixed `2 * width` byte format. Width-1 clients keep the same wire
format and behavior. Wider two-seat clients require the updated Room and ESP
endpoint; ordinary width-1..4 input support in other profiles is unchanged.

While its ticket is pending, this opt-in profile consumes queued passive Room
`!M/00/00` beacons. All other deferred bytes and partial records retain their
order. This prevents a long title wait from filling the stock output queue and
blocking the authenticated ticket behind it. Other profiles keep their existing
stock-output preservation behavior.

The host ESP stops before sampling another frame and sends `UR_ADMIT` (14).
Its frame is the next timeline frame plus 64, avoiding all delayed samples from
the solo timeline. Room accepts this only from the host, with both seats bound,
and a base 64..128 frames beyond its recovery floor. It discards the old input
history, moves both recovery cursors to that base, and broadcasts a phase 1
roster. For profile 9 the roster frame carries this new base; payload bytes
retain the active, pending, phase, ready, epoch layout of profile 8.

Both ESPs reset pacing and session checks at the boundary. An EXCHANGE now
returns status `UE_JOINING` (`0x08`) and one role byte (1 upload, 2 download).
The cartridge freezes its simulation and sends `UE_JOIN` (26) transactions:

| Role | Request arguments | Successful reply arguments |
| --- | --- | --- |
| Upload | offset LE16, 1..16 state bytes | none |
| Download | offset LE16 | 16 state bytes |
| Commit | `ff ff`, total length LE16 | none |

The ESP owns a bounded 1536-byte state buffer. Uploads must be contiguous;
repeated bytes must agree. Download returns WAIT until the complete requested
chunk has arrived. Lengths exceeding the buffer fail. UART retries retain the
usual immutable transaction/tag semantics. Applications using full 16-byte
downloads must pad their state to a multiple of 16.

The host ESP streams its completed image over reliable OOB channel `0xcf`.
Each record contains offset LE16, total LE16, roster epoch LE16 and up to 122
state bytes. The receiver requires the host seat, current epoch, exact next
offset, consistent total and bounded length. Ordinary chat is unavailable
during this profile's transfer. OOB retransmission handles data and ACK loss.

Commit announces readiness through `UR_ADMIT` with the sender's seat mask.
Room moves to phase 2 only after both seats commit at the same base. Each ESP
then primes the agreed neutral input delay, acknowledges JOIN commit, and
resumes ordinary confirmed input exchange. No application step runs on a
partial snapshot. Periodic checksums, barriers and terminal END use the
existing services against the two-seat timeline. A failed transfer ends the
session; it never resumes from partial state. This supports one admission,
not reconnecting an eliminated/disconnected player or replacing the host.

Joust transfers 1213 packed gameplay bytes, CPU carry, and its LE16 completed
step counter (1216 bytes). The host performs the normal protected Player 2
spawn before uploading, preserving Player 1's score/lives and the wave. The
newcomer copies state directly into its existing gameplay RAM while frozen.

`tools/check_minimal.py` includes the drop-in endpoint suite with ASan/UBSan:
full image, dropped data/ACKs, bounded reads, joint commit, delay priming and
admission-control retry priority. Joust's `tools/check_joust_room.py` exercises
two actual cartridges against private Identity/Room services. Hardware timing
and electrical behavior still require physical testing.

## Four-seat drop-in

A START with one local seat, four total seats and `UR_DROPIN | width` opts
into repeated admissions, with width 1..4. Existing two-seat width-1 clients
keep their original wire format and one-admission behavior. Four-seat tickets
advertise capacity mask 15; rosters advertise the actual humans. Every RUN
returns four packed seat inputs (`4 * width` bytes), with zero placeholders
for slots still owned by bots.

A four-seat JOINING reply adds the active human mask after the role byte.
At each admission the host stops before the next simulation step, Room freezes
the current bound participants, increments the roster epoch and starts a new
input timeline 64 frames ahead. All existing non-host players and newcomers
receive the host snapshot. This removes any harmless one-frame difference in
where existing consoles paused. They must not continue simulation or read
partially restored game state until JOIN commit succeeds for everybody.

A player binding after the admission cutoff stays pending until the host
requests the next admission. Slots remain assigned for the session; this is
not reconnect support, host migration, or automatic replacement after a
human disconnects. Snapshot length is still capped at 1536 bytes. A fresh
pacing deadline begins after commit, so a long transfer does not consume the
missing-peer timeout. A future-epoch snapshot waits for its roster before it
is consumed; an old epoch is discarded.

MegaDoom uses width 3 (buttons, auxiliary controls, signed pitch), two neutral
delay ticks, and no prediction. Its host snapshot includes the four actors,
remaining bot AI/RNG state, map mechanisms, pickups, projectiles, effects and
logical clocks. The new player inherits the bot unchanged. No AVR snapshot
buffer is allocated: the game streams its existing SRAM and SPI RAM through
six-byte uploads and sixteen-byte downloads while frozen. The game ID is
`DOOM4NET`, separate from the previous `DOOMNET` version byte 1.

`tests/test_dropin_four_e2e.py` runs a real TLS/UDP Room service, starts solo,
admits three additional identities successively, transfers 1216-byte images
to every non-host, checks joint commit and four-seat width-3 input exchange,
and injects dropped/duplicate input packets. Use
`python3 tests/test_dropin_four_e2e.py` from `custom-firmware/`.

Deployment requires matching Room, firmware and emulator endpoint code. A ROM
build alone cannot add this protocol extension to installed ESP firmware or
to an already published browser emulator.

## Native bot replacement

The optional `uzenet-doom-bots` service compiles the cartridge's gameplay as
native C and sends normal player inputs. Room permits targeted, join-only bot
leases only for certificate public-key pins listed in `UZENET_DOOM_BOT_PINS`.
Without that configuration the extension is disabled. Bot discovery and
targeted joins use TLS opcodes `0x7c` and `0x7d`; they do not expose traffic keys
through the game-facing UART API.

A human can replace a pinned native bot in a full four-seat `DOOM4NET` room.
Room revokes the old lease, keeps its seat reserved for the human and requests
the normal host snapshot handoff. A pending admission may finish first, with
a bounded five-second wait. This does not make ordinary human disconnects
replaceable or change other games' matchmaking.

For four-seat drop-in rosters, payload byte 7 (packet byte 31) contains the
replaced-seat mask for that admission epoch. On the new epoch, clients discard
those seats' old direct-peer, pacing and reliable-message state before
receiving the snapshot. Peer generations remain monotonic across replacement.
The server binds pair keys to both traffic leases; an authenticated newer lease
can rotate the replaced peer's key. Old-owner datagrams cannot authenticate as
the new occupant. Initial direct connections and NAT address refreshes keep
their existing wire format.

Matching Room, firmware and emulator endpoint updates are required before
enabling native bots. See [native bot setup](../uzenet-doom-bots/README.md).
