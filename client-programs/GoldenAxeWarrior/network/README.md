# Golden Axe Warrior co-op

Choose **UzeNet** on the title screen, then **Continue** or **New Game**.
To disconnect, pause with Start, press Select, and confirm Return to Title.
Both players need the same build and an ESP already provisioned for the custom UzeNet UART v4
Room service (service API 6+, persistent owner-state profile 11). The game
uses game ID `GAWCO001`, private room 1, and two seats. Build compatibility is
derived from game assets and gameplay/protocol sources.

Apply the included [ESP firmware fix](uzenet-live-reconnect.patch) to the
custom firmware and rebuild/flash the module before using this ROM. API 6
clears reliable per-peer IDs and partial UART message cursors on LIVE roster
changes. This fixes one-sided disconnect/replacement; the public Room server
and network wire format are unchanged. This workspace only generates the
patch and tests patched source copies; it does not flash or modify shared
firmware. `python tools/prepare_network_firmware.py` regenerates the patch
against the local firmware source, failing if its anchors changed.

The ESP's current UART baud switches from its saved 9600 boot baud to 57600.
Credentials and saved configuration are never written. Disconnect resets the
ESP back to its saved boot configuration. A failed connection returns to solo;
return to the title and choose UzeNet again to retry.

## Gameplay

Movement is local and never waits for the network. In the same room, each
player sees a blue-tinted peer. The resident player controls the room's
enemies, projectiles, floor changes and drops. Near-simultaneous entry uses a stable seat
tie-break. A departing authority hands the latest complete accepted state to
the remaining player. A returning player follows that resident. Players in
different rooms each run their own occupied room.

The attacker detects axe hits against the enemies displayed on their own
screen. A trusted report identifies the room/battle, enemy incarnation, swing
and request. The authority applies the fixed axe damage without rechecking
distance against its newer enemy position. An already-dead or replaced enemy
cannot be hit again by a stale request. There is no friendly fire or
player-to-player body collision.

Complete snapshots include enemy HP, deaths, split children, stun, firing state,
projectiles, drops and the complete floor-change bitmap. Confirmations carry the resulting complete state too,
so a confirmed kill survives authority handoff. A pickup consumes one
authoritative drop and rewards its collector once. Health, horns, purchased
keys (bought or dropped) and consumables remain personal. Clients also report weak-shot reflection
and projectile contact, identified by projectile incarnation.

Inventory, map and dialogue stop the local actor while an online battle
continues. Shooting enemies can aim at either nearby player. Each player
handles damage to their own health. Death/retry can reload their checkpoint;
returning to the title disconnects first. New Game preserves the saved
checkpoint until you explicitly save again.

Explored-map bits and permanent quest facts merge monotonically. The current
section has no quest-reward earning events yet; the shared, saved 16-bit quest
field is ready for that content. Quest IDs must receive stable meanings as
quests are ported. Purchased shop items are not quest rewards. Saving is the priest's explicit
local checkpoint action. Only the current checkpoint layout is accepted.

## Protocol and limits

`game/coop.c` is hardware-independent. `network.c` adapts the client API and
approach from `../M14Test/` (LinksAwakening). The local `un_minimal.h`,
`un_wire.h` and `un_minimal_avr.S` snapshot the custom UzeNet client. Shared
firmware, kernel and reference projects are not modified.

LIVE keys 0, 1, 2 and 3 carry presence, hero pose, quest/low-map facts and
high-map facts. Presence has an eight-bit room ID, seven-bit capped residency,
an authority bit and a 16-bit battle epoch. Visited flags now span 32 bits. The
roster generation is a separate session ID. Reliable OOB channel `A7` carries
complete messages:

| Message | Bytes | Contents |
| --- | ---: | --- |
| Battle snapshot | 125 | Header, seven enemies, four projectiles, terrain, flight state and two statue timers |
| Trusted request | 14 | Header, action, slot, incarnation, direction/swing |
| Confirmation | 128 | Complete snapshot, accepted request ID, pickup award |

The ten-byte header contains `G`, protocol version 8, type, room, battle epoch,
sequence and roster/session ID. Whole messages are validated before commit.
Old snapshots, sessions, rooms, battles and spawn incarnations are rejected.
A bounded eight-event queue and one unconfirmed request provide ordered,
duplicate-safe actions. Confirmed rewards cannot replay.

Snapshots are staged before commit and TX snapshots stay immutable during
upload. Reads alternate with writes so full reliable lanes cannot deadlock.
Partial messages from old rosters are drained. Presence expires after about
three seconds. Solo play resumes from the latest accepted state; if no initial
snapshot arrived, the local encounter is restored. A partition can produce
separate solo battles. Reunion reconciles temporary state to one resident
authority while retaining merged permanent facts.

One bounded UART operation per sync uses RX priority and PA7 flow control,
with a 32-byte RX ring and eight-byte TX ring. It replaces balanced mixer
padding and preserves its extra working registers. HSYNC remains 217 cycles,
EQ remains 66, with the same sync edges. Foreground services UART while waiting
for the next game tick; there is no network input barrier.

This first build displays received battle snapshots directly. It does not
interpolate enemy motion or predict enemy deaths. Remote motion and hit
confirmation can visibly lag, especially with added serial/network latency.
The compositor has 30 RAM tiles to leave networking/stack space. Both heroes
receive priority before shots and enemies; crowded scenes may omit whole
distant poses. Matching battle state does not imply pixel-identical views or
simultaneous display updates.

## Verification

`python tools/check.py` covers trusted hits after a target moves away, duplicate
and old traffic, incarnation changes, atomic snapshots, single pickup rewards,
authority handoff, projectile reflection, menu behavior and quest saves, plus
the existing gameplay/audio checks. Lossless SPI music decoding is checked
against long-running original-driver traces for all 13 tracks, including
natural loops and one-shot endings.

On this Windows workspace:

```text
python tools/build_network_test.py
python tools/check_network.py
```

The first command builds a private Windows version of the reference UART-probe
emulator and real UzeNet endpoint/reliable-message/authentication code. Windows
BCrypt supplies HMAC-SHA256 in place of the firmware test adapter's OpenSSL.
A socket facade injects delay, loss and duplicates. The test exercises two
private AVR emulators and records results/screenshots under
`default/.build/network-test/`. It never attaches to a user's emulator or
connects to a public server.

Hardware UART/ESP operation, public Room service interoperability and perceived
latency still need hands-on validation. Names and chat are outside this implementation.


The expanded pair test passed 10,364 fields with no UART overruns, including
mode selection, trusted hits, one-time pickups, authority handoff and
Return-to-Title/rejoin while both players streamed music from BL5-loaded SPI
RAM. It confirmed personal health/MP pickups, shared freeze clocks, and packed
leaf-charge state under delayed, dropped and duplicated traffic. Both clients
then traversed into the graveyard, exercising room ID 15, its highest visited
bit, and the second background tile window. It also confirmed high visited
facts, one-time personal key pickups, room-16 terrain changes and terrain
preservation through authority handoff and reentry, then room-17 river travel,
shared surfacing phases and source-20 aimed projectiles. The check waits for settled room
authority and a matching three-axe/two-splitting-slime encounter on both clients. The clock's
short-lived authority effect is checked separately from its reliable receipt;
native tests verify its exact 255-update duration. Minimum measured stack
margins were 321 bytes on both clients with SD-backed maps and sprite patterns.
Asset transfers service UART and field-paced audio during seeks and CRC work.
The fixture injected 2,047 delayed, 186 dropped and 1,861 duplicate records.
The private test HEX includes genuine
resident BL5 services; production GAW.UZE does not include or replace the bootloader.

The eastern graveyard maze (room 16) has 68 floor plots that its type-43
monsters can change. The statue forest (room 25) has 45 such plots. Fourteen bitmap bytes travel atomically with every battle
snapshot and confirmation. A departing authority leaves the accepted floor
state with the resident; reentry restores that state from the resident's
snapshot. Reentry waits for the resident battle epoch and a complete enemy
snapshot in the two-instance check. Leaving an empty room discards its transient terrain. Invalid
unused terrain bits and terrain in other rooms are rejected before commit.
Both clients must use this build. The current application protocol is 7;
only that version is accepted. The underlying UzeNet/Room protocol is unchanged.
Snapshots are 118 bytes and confirmations 121 bytes. Type-46 surfacing and
type-51 jumping phases are validated separately. Source-19/20 shots carry eight
aim octants and a 96-update lifetime. Local axe detection excludes hidden and
splash phases. Trusted hits still apply after the authority changes phase.
Checkpoints use one current format for twenty-nine rooms, with no migration paths.


The deployed original-art title now hands Solo/UzeNet and New/Continue to the
embedded gameplay image through a consumed SPI request. Return to Title first
closes the session, then uses BL5 to restore the original-art title. The full
front-end check exercises both choices and current checkpoint loading; the paired UART
regression uses the private native-menu fixture to keep its existing transport
and battle scenarios independent of repeated program swaps.


The river grove (room 18, original screen 134) continues east from room 17.
Its encounter contains three type-32 enemies, one type-46 river creature in
slot 3, and one empty slot. Surfacing eligibility is generated separately for
each room; its bridge occupies a different metatile than room 17's bridge.
The expanded pair check traverses this border on both AVRs and confirms the
matching encounter, visited bit 18 and the slot-3 aimed projectile.


The sea coast (room 19, source 135) adds two slimes, two river creatures and
one type-51 jumper. Its phase and carried animation counter share one byte;
the same accepted snapshot resumes through authority handoff. Airborne Y can
be negative: the compact byte is sign-extended for that enemy on receipt.
The pair test covers its peak-fired source-19 shot, signed Y, and handoff.
Source-19 shots deal eight damage and may be reflected, reversing both aim
signs. Source-20 shots retain twelve damage and shield penetration.


The western extension adds native rooms 20 and 21 (source 144 and 160).
Both paired AVRs traversed the genuine west/south boundaries, agreed on the
four-axe/slime and four-slime encounters and retained visited bits 20 and 21.
The current 30-byte checkpoint packs life/MP/item flags to fit up to 24 rooms;
only the current layout is accepted. The current protocol-7 snapshot also carries the flying enemy steering state.


The western junction is native room 22/source 128. Its single flyer uses ten
additional snapshot bytes: 8.8 center X/Y, signed velocity X/Y, orbit phase
and growing radius. The two wing-animation frames and firing timer travel
in the normal actor row. Invalid radii/velocities or multiple flyers are rejected
before any battle state is committed. Ownership transfer preserves these values,
including while the flyer is frozen. There is no protocol-4 compatibility reader.

The current paired run passed all 8,570 fields with zero UART overruns. Both
clients entered room 22, received the aimed shot and complete flight state,
and preserved that state when authority left. The minimum stack gap was
226 bytes on each AVR, above the required 128-byte measured margin.


Native rooms 23 and 24 are the river bend and ocean shore (source 161/176).
The current battle wire layout is protocol 8. In-memory defeated flags now pack
seven bits per room; snapshots still carry the current room mask as one byte.
The current checkpoint saves meaningful original spawn flags and all 32
possible visited bits, with no old-layout reader.

The current 8,570-field run also passed both new area transitions, a genuine
trusted-client kill in room 23, synchronized packed defeat flags without
corrupting room 24, and visited bit 24 in the fourth map byte. Minimum stack
gaps were 226 bytes on both AVRs; no UART overruns occurred.


The statue forest (native room 25/source 81) adds two independent environmental
firing timers to the complete snapshot. The
statues occupy original background cells, while all four source type-43
monsters retain their own actor slots. Source statue actors are not replaced
with targetable monsters. Their shared freeze counter has an independent
byte in the current snapshot. On takeover without a snapshot,
both firing timers restart at 64; an accepted snapshot preserves both timers
and the remaining freeze duration. The 45 eligible terrain bits in this room
and 68 in room 16 are validated separately before committing a packet.

The UART OOB reassembler accepts a one-byte final payload fragment. Earlier protocol
6 snapshots were 113 bytes, so their eighth 16-byte read contains one byte.
The paired test exercises this during the initial complete snapshot as well
as later room states; empty/malformed fragments remain rejected.

The current paired run also entered room 25 on both clients, confirmed its
complete four-monster encounter, observed source-20 statue shots, replicated
both firing timers and the 45th floor mark, and retained those timers through
authority handoff. It completed 10,364 fields with no UART overruns; measured
minimum stack gaps were 321/321 bytes, above the 128-byte runtime requirement.


Protocol 7 adds the larger terrain bitmap: room 16 has 68 plots, room 25
has 45, and room 26 has 105. Snapshots are 118 bytes and confirmations 121;
only the current protocol is accepted. Room 28 adds temple statues using
the same independent timers and shared freeze carrier as room 25.

TX and partial RX packets are staged separately in SPI RAM at 127680 and
127808, in 128-byte slots. One internal 128-byte buffer is reused only for
complete serialization/deserialization and outgoing chunks. New TX creation
cannot destroy a partial RX, and RX completion cannot change an in-flight
TX. Reassembly validates size, source, channel and contiguous offsets before
publishing a complete message. SD load callbacks and audio run between
bounded foreground SPI operations; the mixer ISR never uses SPI.

The pair regression now audits unused packet-slot bytes and the following
free region with canaries, then reads back the complete resident music and
sprite banks after the network/SD/handoff sequence.

The final protocol-7 pair run completed 10,364 fields. Both clients traversed
the new clearing/eastern-forest/temple route. The 105th ground-change bit was
created by native AI, replicated and retained through handoff. Temple statue
timers also survived handoff. All packet-slot canaries remained intact, and
both complete 119,317-byte music catalogs and 7,584-byte sprite banks matched
the generated assets after live network and SD traffic. The run injected
2,047 delayed, 186 dropped and 1,861 duplicate records with zero UART overruns
at 57,600 baud. Minimum free stack was 321 bytes on both AVRs. No physical
hardware or public-server validation is claimed.


Current protocol 8 supports seven enemies in every atomic battle snapshot.
Each enemy uses eight bytes: X/Y, packed kind/HP, packed direction/stun,
full-byte movement timer, freeze/loot byte, phase and generation. Kind uses
an explicit twelve-entry code table; undefined codes, HP 15, stun above 20
and the reserved high bit reject before any state is changed. Statue freeze
has its own byte beside the two firing timers, independent of enemy slots.
The snapshot is 125 bytes and confirmation 128, within the existing firmware
message limit. Only protocol 8 is accepted; Room profile 11/API 6 is unchanged.

All original spawns in the current rooms are included: six slimes on room 8's
west road, three floor changers and three snakes in room 16, and four strong
axe enemies plus three splitting slimes in room 20. Seven runtime kill flags
per room are packed across bytes; checkpoint tag 15 saves 126 meaningful
original spawn flags in a 136-bit encounter area. Ten encounter bits remain
free; the current 32-bit visited mask is full.


The final protocol-8 encounter regression (`tools/check_network.py --encounters-only`)
passed 5,194 fields, joining through the real UART/service handshake before
traveling through rooms 20..28. It exercised a real guest axe hit on slot 6,
then moved the authority's target away before delivery, confirmed the kill
and seventh defeat bit, handed authority over and re-entered the same battle.
It also checked flyer state, high-room kills, the 105th terrain mark and both
statue-room handoffs. The free SPI-region canary remained intact; both music
catalogs and sprite banks matched byte for byte after live traffic and SD loads.
The run injected 923 delayed, 83 dropped and 838 duplicate records, with zero
UART overruns at 57,600 baud. Minimum stack gaps were 291/282 bytes. No physical
hardware or public-server validation is claimed.

The focused option skips the already exercised general combat/reward/reconnect
prefix; omitting it runs the complete sequence. Controlled travel fixtures
restore life immediately before crossing: online battles continue during
network waits, so a dead fixture player otherwise correctly cannot walk.


Native rooms 29/30/31 are source screens 100/164/177: the snake grove east of
room 11, the field south of village room 2, and the shore east of room 24.
They have complete five/five/four-monster encounters. Application protocol 8
and its 125/128-byte state/confirmation sizes stay the same; build identity
includes the new assets and room count. Visited bit 31 travels in LIVE key 3.

The final `--extensions-only` regression joined two private AVR clients and
passed all three actual entry/exit/return routes, matching encounters, trusted
guest kills after authority-side target movement, kill receipts, neighbor-mask
isolation, takeover and re-entry with retained kills. Clearing visited bit 31
on one client then receiving it again proved the highest LIVE fact bit.
All 119317 music bytes and 7584 sprite bytes matched on both devices after
network/SD activity; the free SPI-region canary stayed intact. The 3808-field
run injected 661 delayed, 60 dropped and 601 duplicate records, with zero UART
overruns at 57600 baud. Minimum stack gaps were 289/289 bytes. This focused
option skips earlier scenarios; the default and --encounters-only modes also
run the new areas after their existing checks. No physical/public-server
validation is claimed.
