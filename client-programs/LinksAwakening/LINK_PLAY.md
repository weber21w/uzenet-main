# Link Cable development

This build implements live joining, disconnect recovery, player identity,
keyboard chat, shared permanent progress and a visible remote Link. Players
are nonblocking, with no friendly fire. Remote swords assist against local
enemies; each client owns its enemy simulation and ordinary drops.

## Playing and joining

Both machines use this ROM and its matching SD assets. Configure CUzeBox's
Serial route to **TCP serial**, using the same port: one server and one client
(or its local auto mode). The game itself uses 9600 baud, 8N1, through the
Uzebox UART. The automated test uses the bundled emulator's UART TCP route;
physical cable operation still needs hardware validation.

On file selection, L selects Link 1, R selects Link 2, and Select selects solo.
During gameplay, hold L and tap Select for Link 1, or hold R and tap Select for
Link 2. Hold both shoulder buttons and tap Select to disconnect. These actions also work during NPC
dialogue and preserve the current room, position, health and conversation.
Normal Select still returns to file selection. Changing to another file
disables the old link; enable it again for the new player.

There must be one Link 1 and one Link 2. Either can begin alone, join late,
disconnect or be replaced. These roles do not make local movement wait for a
host. After about three seconds without valid traffic, remote presence and
name validity expire. The game continues, keeping accepted progress. Handshake
and snapshot messages continue so the connection can recover automatically.

The five-character file name is announced repeatedly after the handshake.
The receiver stores five ASCII characters and a terminating zero in SPI RAM
at **0x1F000–0x1F005**. This starts immediately after the scrolling framebuffer.
`link_named` distinguishes a current announcement from an old cached name.
Peer pose is a five-byte latest-value record in SRAM; after half a second
without a fresh pose it becomes absent, independently of the connection.

## Keyboard and notifications

The first name announcement in a connection displays `MARIN HAS JOINED` in
the bottom eight pixels for about three seconds. Repeated announcements do
not repeat the notification. Rejoining or replacing a player announces them
again. This temporarily covers the bottom HUD row; the HUD continues updating
underneath and reappears without a redraw when the banner expires.

Use the Uzebox **Uzebus keyboard adapter on controller port 2** (the kernel's
keyboard interface). In CUzeBox, use its keyboard emulation/passthrough facility.
A PC USB keyboard is not directly compatible with an unmodified Uzebox.
Controller port 1 continues handling gameplay. During linked gameplay:

Keyboard polling is **off at startup**. Hold both shoulder buttons and tap
Start after connecting to enable it. This is explicit because CUzeBox's
automatic dongle detection captures PC keystrokes and otherwise steals the
normal keyboard-to-gamepad controls, including Start on the title screen.
Use a gamepad for gameplay while keyboard capture is active. Reload the ROM
to return to the default input mode (or use CUzeBox's keyboard bypass control).

- Enter starts a message; Enter again sends it.
- Backspace deletes; Escape cancels.
- Up to 127 characters: letters, digits, spaces and `: ! ? . , - '`.
- The composer shows the last 20 characters on the same single HUD row.
- The first received segment shows the sender name and 13 characters; later
  segments show 20 characters. Each segment stays for about three seconds.

One outgoing message is retained until acknowledged; Enter cannot start
another while that send is pending. An eight-message FIFO in SPI RAM holds
received messages, including the one being displayed. Composing pauses playback;
closing the composer restarts the current message from its first segment.
New messages that arrive when all eight slots are occupied are acknowledged
and discarded in their entirety, even if space opens during their reception.
Existing queued messages are preserved. The saturating `chat_dropped` counter
records overflow drops for debugging. There is no scrollback or growth into
additional gameplay rows. Disconnecting cancels pending chat;
messages are never resent to a replacement participant. Dialogue and gameplay
continue locally while typing. Automated tests inject decoded keys, then check
native editing and actual UART delivery between two CUzeBox processes. The
physical keyboard adapter and manual emulator keyboard input still need testing.

The display text is at `0x1F010–0x1F023`, outgoing text at `0x1F780–0x1F7FF`,
and the composer at `0x1F800–0x1F87F`. Eight 128-byte queue slots occupy
`0x1F880–0x1FC7F`, still within the same 128 KiB SPI RAM device. Incoming
fragments go directly into a reserved queue slot; incomplete messages never
become visible. Each slot contains up to 127 characters and a zero terminator.
Two 640-byte banner images live at `0x1F100–0x1F37F` and `0x1F400–0x1F67F`.
One glyph is prepared per frame, then scanout switches to the completed image.
Typing therefore has up to a third-second display delay after the last edit.
No sprite scratch tiles are consumed. Normal, scrolling and banner scanout all
retain 1,820 cycles per line and the same first-pixel position.

## What is shared now

| Fact | Effect on each player's selected file |
| --- | --- |
| Shield obtained | Unlock shield |
| Sword obtained | Unlock sword |
| Eastern-field seashell collected | One seashell, once |
| Bush shells in A6, 8B, E9 and F8 | One reward per location and selected file |
| Forest chest opened | Open chest and one seashell, once |
| Cave chest opened | Open chest and 50 rupees, once |

The merge is monotonic: received facts are ORed with local facts. Rewards are
applied only when the corresponding local fact changes from false to true.
Simultaneous collection, repeated delivery and reconnect therefore cannot
duplicate these rewards. A new participant receives the same one-time rewards
on their own selected file. Facts earned on that file are also shared back.
Health, position, dialogue, intro animation and ordinary combat are personal.
Three files persist through the EEPROM journal, including permanent shell
flags. Each file has two CRC-checked generations for interrupted-write recovery.

Dialogue is never remotely opened or advanced. Facts can arrive during a
conversation, while its visual refresh waits until normal room rendering.
Remote HUD updates and chest patches are spread over small bounded pieces.
Room reloads always apply the complete chest state immediately.

## Wire protocol v3

Each packet is eight bytes: `A5 type payload[5] crc8`. CRC-8 uses polynomial
`07`, initial value zero, over type and payload. A damaged packet is discarded;
the parser searches its remaining bytes for another start marker. The receiver
requires a permanent fact in two valid snapshots before accepting it.

| Type | Five payload bytes |
| --- | --- |
| 1 HELLO | role, version, local nonce low/high, `4C` |
| 5 ACK | role, peer nonce low/high, local nonce low/high |
| 4 NAME | five ASCII name characters |
| 3 FACTS | role, session token low/high, fact bits low/high |
| 2 POSE | outdoor room, interior, x, y, pose/state |
| 6 CHAT | session token low/high, sequence/index, two ASCII characters |
| 7 CHAT_ACK | session token low/high, sequence/index, zero, zero |

Both roles validate the protocol version, opposite role and echoed nonce.
Their session token combines the host nonce with a rotated guest nonce. A replacement peer
invalidates old presence/name state; snapshots with another session token are
rejected. Nonces protect against ordinary stale traffic, not malicious peers
or guaranteed uniqueness across arbitrary power cycles. This is a trusted
two-player cable protocol, not an authentication scheme.

POSE uses interior 0 for outdoors, authored IDs for interiors, 240–249 for the
ten dungeon sets, 254 for the opening bedroom, and 255 for absent/loading/menu. Its last byte
contains the graphic/animation index in bits 0–4, dialogue in bit 5, sword
active in bit 6, and zero health in bit 7. It reports the player's own state;
it is not input lockstep. Transport is ordered, and poses are replaceable.

HELLO is periodic and ACK has send priority. Names repeat twice a second,
facts about five times a second, and poses about twenty times a second.
While not ready, the scheduled HELLO slot takes precedence over a pending
ACK; this prevents aligned retries from starving one participant's introduction.
Congested TX skips replaceable samples instead of blocking local input.
Snapshots repair lost event traffic without an unbounded reliable-message
queue. Future flags must get stable IDs; changing meanings requires a protocol
version change. Bits 0–6 represent shield, sword, A3 shell, forest chest,
cave chest, opening owl and forest owl. Bits 7–10 represent the A6, 8B, E9
and F8 bush shells. Bit 11 represents toadstool ownership. Both bytes are
merged. Bit 12 is the first Witch powder unlock; bits 13–15 are reserved and
ignored. The unlock grants 20 personal charges only if not already owned;
duplicate facts never refill spent charges. Both the unlock and charge count
persist per file. Personal dialogue and brewing continue independently when
a peer finishes first. Toadstool/powder ownership never awards a shell.
X casts powder (browser W). Charges and repeat mushroom pickups are personal.
Bit 7 of the saved personal count byte represents a carried refill mushroom;
the low count is then zero. A local Witch exchange consumes that carrying
state for 20 charges. A duplicate shared unlock cannot consume a carried
mushroom or refill existing charges. The toadstool and powder fact bits remain
historical progression and are never cleared for consumption. Item selection,
enemy transformations and other powder quest interactions remain unfinished.
Powder burn defeats use each client's local enemies and ordinary drop choices,
like local sword combat. Remote assistance remains sword-only. The new resident
response mask contains the source damage-9 FE results; it adds no shared facts,
packets, actor slots or permanent save state.

Both peers must use this version; version 2 ignored facts above bit 6.
Chat carries up to 64 two-byte fragments with a zero terminator (any byte
after a terminator in the same packet must also be zero). The control byte
contains a two-bit message sequence and six-bit fragment index, 0–63.
Each fragment waits for its matching acknowledgment and retries
after eight serviced frames; duplicate fragments are acknowledged without
redisplaying completed messages. A new sequence must start at index zero.
Chat uses gaps after handshake/name/fact traffic and before replaceable poses.
Both data and acknowledgments validate the session token. The ordered cable
and bounded outstanding message make the two-bit sequence sufficient here.

There is a 32-byte RX ring (31 usable bytes), overflow detection, an eight-byte
TX packet buffer (all eight usable), and an eight-byte parser. At most eight
received bytes and one checksum/resynchronization attempt are processed per
gameplay frame, including a stream containing repeated start markers. On overflow, partial input is
discarded and periodic traffic repairs the state. Loading/scrolling yields
also service the protocol. No serial ISR can interrupt active pixels: the
inline mixer polls one UART operation per sync in exactly 40 cycles, favoring
RX. The combined normal-sync mixer/UART cost is 253 cycles. Equalizing-pulse
service replaces existing padding without changing its pulse width.

## Continuing gameplay coverage

Keep the trusted-client model: each player owns local enemies and ordinary
drops, while remote swords can assist without pushing or friendly fire.
Duplicate ordinary pickups across clients are allowed. Permanent equipment,
quest events and authored one-time rewards need stable shared fact bits and
idempotent rewards, including save/load, late join and reconnect checks.
Do not add lockstep waits or a single room authority for ordinary combat.

## Checks

`python tools/check_link_uart.py` executes all branches of the linked AVR UART
routine and verifies their constant cycle count and ring behavior.
`python tools/check_link.py` starts two isolated hidden CUzeBox processes,
connects their actual UART TCP routes, and checks late join, names in SPI RAM,
equipment, native chest interaction, independent dialogue, duplicate rewards,
disconnect, replacement by another named file, remote chest pixels and damaged
packet recovery. A second running peer also supplies live UART traffic during
the 40-plus-tile forest deadline test. It never attaches to a
user-started emulator. Results are in `default/link-test/results.json`.
