# Optional Uzenet travelers

Uzenet defaults to **on**. Title item 4 is now **Options**, which contains sound,
Uzenet and nearby travelers. On the trail, **Select** or **O** opens the same
resident Options screen. Up/Down and Start work alongside keyboard numbers and
Return; B or Escape returns to the original trail menu.

The game uses an already configured module's saved TLS connection at 9600 baud.
It does not ask for credentials, issue AT setup/reset commands, choose a server,
or wait for a network operation. Without a working module and the Oregon game
service, gameplay continues normally. Turning Uzenet off immediately disables the
game's UART and stops publishing. The preference survives chapter loads and power
cycles; an erased/invalid preference defaults to on.

Only after Room's link response, ROM identification and the Oregon service's
versioned acknowledgment does the game publish the party leader's name, trail
branch, landmarks, miles, remaining leg distance and journey/raft phase. Updates
are approximately every five seconds. It does not publish inventories or change
simulation state or RNG.

Players meet at the same landmark, or within about ten miles on the same trail
branch. Their in-game dates do not need to match. Different approaches to the
same landmark are allowed; opposite forks and the raft finale are excluded from
encounters. The service tracks one active party per authenticated UID. The current screen shows the closest eligible traveler (UID breaks
an equal-distance tie). Presence expires after 15 seconds without an update.
The client clears encounters after 20 seconds without a service response.

The Travelers screen offers four phrases. Select one with Up/Down or 1–4 and
press Start/Return to send it. Incoming phrases appear on that screen without
interrupting the original game. “Message queued” means accepted by the local
sender; it is not a delivery receipt. The service checks that both players are
still nearby and rate-limits phrases to one per second.

Trading is available as **5. Trade supplies** on the Travelers screen. In the
editor, Up/Down selects a field; Left/Right changes its item or quantity. Keyboard
digits enter a selected quantity. Select Send offer and press Start/Return.
The resulting offer is immutable: each player sees their own exact outgoing and
incoming items and quantities, then selects Confirm and presses Start/Return.
The review screen defaults to Cancel. An edit requires cancelling and sending a
new offer.

One confirmation changes no inventory. After confirmation, the trade screen keeps
the party locked until the server's durable decision is recovered. Back requests
cancellation; it cannot undo an exchange that has already committed. Committed
inventory is applied exactly once, acknowledged, and the local recovery journal
is cleared before normal gameplay resumes. Ordinary offline play is unaffected
when there is no confirmed exchange awaiting recovery.

A pending exchange survives a cold start. The game restores its saved party and
resolves that same transaction before allowing gameplay or a new party. The
journal uses internal EEPROM, with no SD writes or application flash writes.

## Deployment

Copy only **`default/OREGON85.UZE`** to the Uzebox SD card. It still contains its
padded programs and appended data through packrom `dependency=`. No extra SD
files, including network configuration files, are needed by the game.

The network host separately needs the Oregon sidecar. Its implementation is
`server/oregon_service.py` and uses Python's standard library. On a Uzenet Room
host with the authenticated service bus available, run:

```sh
python3 oregon_service.py --room-socket /run/uzenet/room.sock \
  --trade-db /var/lib/uzenet-oregon/trades.sqlite3
```

Run it with access to Room's local socket and a writable, persistent database
directory. Preserve that database across service updates/restarts: it contains
authoritative transaction decisions and receipts. It opens no public listener and uses
the authenticated UID supplied by Room, rather than a client-supplied sender ID.
The production sidecar is enabled on uzenet.us as `uzenet-oregon.service`
(activated2026-12-17), using `/var/lib/uzenet-oregon/trades.sqlite3` for durable
trade decisions. Catalog entry54 publishes build2026121603. The client remains
playable offline if its configured module or service is unavailable.

## Protocol and implementation

- ROM identity: `OREGON85`, standard `UZROMID1` marker, build 2026121603.
- UART: U2X, UBRR=372, approximately 9596.6 baud on the Uzebox clock.
- Boot probe: `37` / `38`; identification is
  `20 "OREGON85" 26 00 00 35 20` (TCP-only, no matchmaking room).
- Room sends a three-byte RSVP after initial identification. Across an AVR
  restart the module may retain the already identified TLS socket; after the
  RSVP timeout the client retries the versioned service hello on that socket.
- Client/service framing: gameplay tunnel `[F2][length][payload]`.
- Payload prefix: ASCII `OT`, protocol byte `01`, opcode.
- `00` hello; `80` acknowledgment (each exactly four payload bytes).
- `01` presence: route, landmark, destination (u8 each), miles and remaining
  (u16 little endian each), phase (u8), leader name (10 bytes, NUL terminated).
  Fractional remaining distance rounds up to avoid treating a partial mile as
  arrival at the previous landmark.
- `81` nearby: UID (u16 LE) and name (10 bytes); UID zero means nobody nearby.
- `02` phrase request: recipient UID (u16 LE), phrase 0–3 (u8).
- `82` delivered phrase: authenticated sender UID (u16 LE), phrase (u8).
- Room/sidecar framing: `[uid:u16 BE][tunnel:u8][length:u16 BE][payload]`.
  This is Room's service bus, not the separate `uzenet-tunnel` LOGIN protocol.

UART receive polling replaces the existing 54-cycle audio delay slot. Empty,
received-byte, full-ring and framing/parity/overrun-error paths all take exactly
54 clocks. The existing audio/SYNC ABI remains 144/143 clocks. There is no
additional UART interrupt. A 64-byte ring is drained with a bounded 32-byte budget
once per field. Transmit sends at most one byte per field and never spins on UART
readiness. Network parsing runs without SPI access; ordinary menus stay resident.
The three preference bytes at EEPROM 0x6f0–0x6f2 are written only when the user
explicitly toggles Uzenet. Heartbeats and conversations write neither EEPROM nor
application flash. Confirmed trades journal the complete party and transaction
in two EEPROM slots at 0x0200/0x0300; records publish their CRC-protected contents
last. These slots precede graves at 0x0400 and are separate from the kernel
header, scores, preferences and chapter handoff. Trade confirmation/application
and receipt clearing write EEPROM; trades never program application flash. The 165-byte version-5 party transfer format is unchanged.

Tests: `tools/verify_uzenet.py`, `tools/test_online_service_room.py`, and
`tools/test_online_emulator.py`. The latter two require local Uzenet sources and
CUzeBoxEX fixture tools, generate temporary local identities, and never contact
production services. Linked renderer and audio checks cover every byte-pair path
and all UART/audio timing branches.

## Trading protocol and verification

Trading uses prefix `OT 02` inside the same F2 gameplay tunnel; ordinary presence
and phrases retain `OT 01`. The transaction store is optional for compatibility
with older sidecars, so launch the updated sidecar with `--trade-db` to enable it.

Messages: 03 proposes peer UID plus six exact term bytes; 04 confirms transaction
ID plus those same local term bytes; 05 queries by ID; 06 requests cancellation;
07 acknowledges durable application; 08 polls an outstanding offer. IDs are u32
little endian; each term is item u8 plus quantity u16 little endian. A recipient's
terms reverse outgoing/incoming. Reply 83 contains ID, peer UID, decision
(0 pending/1 committed/2 aborted), local/peer confirmation and receipt flags,
then the six immutable local term bytes.

SQLite WAL and synchronous FULL record commitment before sending a reply. A
committed transaction never expires or becomes aborted. An undecided offer aborts
when its parties are no longer nearby. Queries and receipts remain valid after
presence expires. Both receipt records must complete before either party starts
another exchange. A transaction missing from a lost/replaced server database must
not be guessed to have aborted; the client stays locked awaiting a known decision.

The two-slot client journal stores a full party snapshot and transaction before
confirmation can be sent, then a full post-state before acknowledging. Startup
selects the newest valid record and resumes that transaction. Duplicate commit
replies apply no further delta. Both journal markers are cleared only after the
server acknowledges the applied receipt. A reboot during clearing can restore
either valid pre/post snapshot and recover the same final inventory.

Clearing active markers deliberately retains the CRC-protected post-state bytes.
Before a new confirmation, the client checks both slots for previously applied
transaction IDs. It rejects an offer whose ID is no newer than a retained applied
ID, even if a stale OPEN message is followed by an old COMMIT. This check also
works after a cold start and after normal marker clearing. In review, a terminal
server decision closes the old offer rather than offering it for confirmation.
Recovery of an already confirmed/applied journal still resolves that journal's
own ID normally. Newer transactions remain available. This relies on the existing
persistent server database's monotonic transaction IDs; its ID counter must not
be reset or reused.


`tools/verify_online_trades.py` tests the durable server and service protocol.
`tools/verify_exchange_journal.py` executes the actual portable C with interruption
at 189 preparation writes, 189 commitment writes and six clearing boundaries.
`tools/test_exchange_emulator.py` tests two actual ROMs over emulated saved ESP TLS
and real local Room/Identity services: one-confirmation cancellation/disconnect,
lost commit replies, restarts before and after application, duplicate replies,
cancellation racing with commitment, and completed-offer replay before/after
a cold start followed by a legitimate second trade. Flash/SPM guards remain active through
ordinary trades; cold startup's existing journey load is the only recovery load.
These checks do not certify physical module behavior on real hardware.
