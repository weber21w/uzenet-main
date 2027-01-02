# Uzenet UART v4: ESP-owned game endpoint

This is the sole game-facing UART interface in the current firmware. Stock AT
commands/TCP behavior outside PA7 mode are unchanged. Earlier custom UART
CONFIG/PLAY/TICK/OOB opcodes are rejected by the installed network adapter;
their portable backend remains only for regression tests. UDP authentication,
Room profiles 6/7, direct/relay routes, pacing and redundancy are retained.

## Entry and framing

The existing PA7 pulse/40 ms open-drain ACK/readiness contract remains in force.
ENTERED type `80` now has ten payload bytes:
`'U','N',4,2,capabilities,generation16,tail,batch,40`.
Thus startup validates the automatic baud-based tail without another query.
The AVR must reserve a conservative tail before accepting ENTERED. Tail remains
`clamp(ceil(actual_baud/10000),1,54)+1`, plus the AVR's separate hardware reserve.

Framing remains `7e TYPE PAYLOAD CRC8 7e`, with canonical `7d` escaping. Payloads
are at most 24 bytes. Retaining the established codec preserves resynchronization
after damaged/truncated records and the proven PA7 bounds. The generic transport
is still larger than the desired sub-1-KB target; do not claim that moving game
policy removes the AVR's framing, CRC, flow or entry costs.

## One transaction at a time

Request type `30`: `tag8, operation8, arguments...`.
Reply type `b1`: `tag8, status8, result...`.
Tags start at 1 after entry and increment modulo 256. Exactly one request may be
outstanding. A retry repeats the SAME tag and exact bytes. The ESP keeps the most
recent request and response, including WAIT, errors and message chunks. A changed
request with the same tag, or an out-of-sequence tag, returns ERROR without
changing state. There is no arbitrary old-request retry across another accepted
transaction, reset, or a complete tag epoch. The local UART is ordered; reset
must clear both local queues and session state.

A validated response lets the AVR issue the next tag. A lost/corrupt response
requires an identical retry. A received WAIT instead requires a NEW transaction
to poll again: retrying its tag correctly returns the cached WAIT. The caller
must finish any partially encoded retry before reusing its request buffer.

Status: `80` success/RUN, `40` unread OOB flag, `20` repair required, `10` error.
Zero means WAIT/empty/busy according to the operation. ERROR's next byte is:
1 bad arguments, 2 sequence conflict, 3 not ready, 4 backend failure, 5 exhausted
counter, 6 state checksum mismatch, 7 startup delay negotiation failed,
8 invalid peer metadata. Treat unexpected status/length or sequence failure as a session fault;
never infer permission to simulate from a timeout or corrupt record.

## Operations

| ID | Operation | Arguments | Result after tag/status |
| --- | --- | --- | --- |
| 1 | START | game ID8, compatibility32, room32, local count8, total count8, width/redundancy8, input delay8, rollback window8 | On ready: local mask, all mask, width, seed32 |
| 2 | POLL | none | Same ready result; WAIT while matching |
| 3 | EXCHANGE | Local controller bytes in seat order | RUN: all controller bytes in seat order; REPAIR: first frame suffix8, count8 |
| 4 | CHAT_BEGIN | destination seats, channel, total length | OK or busy |
| 5 | CHAT_WRITE | 1–18 bytes | OK or busy; ESP advances upload cursor |
| 6 | CHAT_READ | none | source seats, destination seats, channel, total, offset, up to 14 data bytes; empty has no result |
| 7 | CHAT_NEXT | none | Next chunk in the same format, or OK with no result after final consumption |
| 8 | CHAT_STATUS | none | 0 idle/delivered, 1 uploading, 2 awaiting remote ESPs; status also carries OOB flag |
| 9 | CREDIT | encoded push byte budget8 | remaining credit8 |
| 10 | REPLAY_READ | none | frame suffix8, all controller bytes for current replay frame |
| 11 | REPLAY_NEXT | none | Next replay frame, or OK with no result when replay completes |
| 12 | SERVICE_INFO | none | service version, feature bits, maximum name bytes, checksum slots, maximum delay |
| 13 | DELAY_POLICY | minimum delay8, milliseconds per simulation tick8 | OK; before START only |
| 14 | NET_STATUS | none | 20 bytes described below |
| 15 | PEER_STATUS | global player seat8 | 14 bytes described below |
| 16 | NAME_SET | seat8, byte offset8, total bytes8, text chunk | OK accepted locally; completed text queues for delivery |
| 17 | NAME_GET | seat8, byte offset8, maximum chunk bytes8 | seat8, total bytes8, offset8, text chunk; WAIT if unknown |
| 18 | CHECK | completed simulation frame32, state hash32 | OK accepted, WAIT if four slots are occupied |
| 19 | CHECK_STATUS | none | flags8, frame32, reference hash32, received seat mask8, mismatch seat mask8 |
| 20 | PROFILE_SET | local controller8, byte offset8, total bytes8, text chunk | OK; completed valid text commits to NVS, only before START |
| 21 | PROFILE_GET | local controller8, byte offset8, maximum chunk8 | controller8, total8, offset8, text; only before START |
| 22 | BARRIER | game-defined label8 | OK when every console reaches this boundary; otherwise WAIT/deferred |
| 23 | END | none | OK after session termination is acknowledged; otherwise WAIT/deferred |

START is issued once. The ESP uses the already provisioned saved mutual-TLS Room
connection, obtains tickets, and initializes play/pacing as the match becomes
ready. The firmware does not silently reconfigure a socket in ordinary AT mode.
POLL replaces the game's former CONFIG/NET_STATUS/PLAY startup state machine. Width is 1 or 2
bytes per seat, up to four seats. The low six bits are width; bit `80` enables
redundant input and bit `40` selects deferred replies (described below).
Room 0 means automatch. Inputs remain opaque game bytes.

Fixed input delay and rollback window are each 0–8. Set bit `80` of the delay
byte to negotiate the initial delay, with the low seven bits specifying its
maximum (0–8); see below. Delay primes neutral (zero) local
inputs and samples for a future frame; the game always uses the returned local
input as well as the remote inputs. Window 0 selects lockstep. A nonzero window
requires real game snapshots and deterministic replay; this firmware feature
does not enable rollback inside SFA2. The game must reserve at least the selected
number of previous frame states and the state before the current frame.

## Optional deferred replies

START's `40` flag makes the ESP retain a pending START, POLL or EXCHANGE until
it can return OK/RUN, REPAIR or ERROR. It does not transmit repeated WAIT
responses. Service the endpoint with `ue_service()` after network updates and
only when the UART reply slot is free. A repeated identical request while
pending neither resamples input nor advances simulation. Once completed, its
reply is cached normally, so a missing reply can be retried.

This is a scheduling option within the same transaction protocol. Leave it
clear when the AVR wants explicit WAIT responses, to interleave chat/status
commands while awaiting input, or to control its own polling schedule. With
it set, one outstanding exchange occupies the transaction slot until useful
input or an error arrives. Network recovery, pacing and OOB delivery continue
on the ESP in either case. The AVR still decides when a granted simulation
step is complete and submits the next exchange.

`client/un_pad.c` is an optional three-byte policy wrapper for deferred,
zero-rollback lockstep. Controlled games use the underlying `um_*` API.
No second framing format or legacy game protocol is introduced.

## EXCHANGE and simulation ownership

The first exchange latches local input. Later fresh exchanges during WAIT may
contain changed button readings, but the ESP preserves the already submitted
sample. A new exchange after RUN acknowledges that the game actually completed
that simulation step and starts the next one. The AVR must not send that new
exchange early. Chat/POLL/retry/push never acknowledge a simulation step.

RUN returns all seats, including latched/delayed local pads, without a frame
counter on the normal UART path. The game increments its own simulation index
once. Lockstep waits for every actual input and pacing permission. Predictive
play repeats each remote seat's most recent actual input (zero before the first)
and retains the inputs actually supplied to the game in ESP RAM.

The ESP compares completed frames against newly arrived actuals, releases only
confirmed history, and identifies the earliest correction. It stops issuing RUN
while repair is pending. Even an all-actual newer frame cannot pass an unresolved
older gap beyond the configured snapshot window. The Room recovery copy remains
retained until its own acknowledgement; a full network history waits rather
than overwriting unacknowledged data.

On REPAIR, restore the state immediately before `first`, expanding its suffix
relative to the game's current index (the distance is at most eight). Then
REPLAY_READ fetches the first frame. Simulate it without drawing/audio/chat side
effects; REPLAY_NEXT acknowledges that replay step and fetches the next. The
last NEXT returns OK without frame data. Retries cannot advance this cursor.
NEXT before the first READ is rejected. Replay returns an immutable input
snapshot: actuals arriving during replay are checked by the next EXCHANGE and
may trigger another repair before RUN. Neither replay command advances the
ordinary simulation clock/pacing frame or resubmits sampled local input.

Games still own snapshots, restoration, game logic and replay side-effect
suppression. No snapshots traverse UART and the ESP never simulates game logic.

## Chat and optional push

The ESP owns full message IDs, upload offsets, read selection and acknowledgment.
WRITE/READ retries return cached results. READ never consumes its chunk; NEXT
explicitly confirms it has been stored/displayed. The final NEXT consumes only
that message, even if a new one arrives before its response is retried. Complete
unread messages only set the OOB flag; text is never unsolicited. A busy outgoing
slot requires a fresh BEGIN/WRITE transaction later, without overwriting it.
Delivery means remote ESPs queued the message, not that remote users read it.

Use the OOB bit already carried by EXCHANGE to begin a CHAT_READ. Continue
the selected message with CHAT_NEXT, then wait for another availability bit.
Poll CHAT_STATUS only when delivery state is needed, with a bounded cadence;
an unread remote slot can retain the outgoing message while gameplay
continues. Account for these optional transactions in the AVR frame budget.
The isolated hardware message bench demonstrates availability-driven reads
and a maximum of one status poll per 16 completed simulation frames; that
interval is a measured test policy, not a protocol requirement.

CREDIT retains optional unsolicited actual-input notifications: type `b0`,
`frame_suffix, actual_mask|OOB, next_sample_suffix, retained_floor_suffix,
remote_seat_bytes`. RUN is always clear. CREDIT retries cannot add credit twice.
Credits count escaped wire bytes, max 255; PA7 separately controls receiver
space. Push is advisory and cannot trigger a simulation step. Games that poll
EXCHANGE need not grant credits or process this optional history notification.

SFA2's two-byte local EXCHANGE is 8 unescaped request bytes; RUN with both pads
is 10 unescaped reply bytes; WAIT is 6. Escaping is data-dependent. Standard
control CAPS/STATUS/FLOW_INFO/PULL/EXIT remain diagnostic/AT ownership operations,
not a second game API. Their older raw semantics are not covered by transaction
caching; the minimal game client does not issue PULL or EXIT.

## Validation and scope

`tools/check_minimal.py` measures the AVR transport and runs codec/retry, endpoint,
PA7 integration and deterministic rollback-model tests under ASan/UBSan.
`tests/test_endpoint_e2e.py` exercises the actual endpoint against live local
Room TLS/UDP for two relayed and four direct peers, with exact input checks.
These are host correctness tests, not physical Wi-Fi/AVR timing measurements.
Stock transport, direct/relay, pacing, OOB and pause-limit regressions remain
part of `tools/check.py`. Deferred replies additionally have 600-frame endpoint
tests and 2,400-frame client/endpoint tests, including loss, retries, held RUN
and two/four-seat layouts. SFA2 now integrates lockstep and UART service;
SFA2 snapshots/rollback and physical hardware validation remain outstanding.

## Optional session services

SERVICE_INFO is available before START. Version 4 returns feature bits `ff`
(bit 5 adds saved local profiles and compact lockstep CHECK):
bit 0 connection status, bit 1 automatic initial delay, bit 2 names,
bit 3 state checksums, bit 4 independent metadata queue, bit 6 barriers and
session termination. Limits are 24 name
bytes, four checksum slots, and eight frames of delay. These services use the
same transaction parser and cache. There are no new unsolicited UART events
or extra bytes on ordinary EXCHANGE replies.

Games use the controlled `um_*` API for these optional requests. Finish the
current transaction before querying a name or status. A deferred EXCHANGE
occupies that slot until its reply arrives; clear DEFER to query while waiting.
Do not feed unrelated replies to the simple `UnPad` policy wrapper. That wrapper
can select automatic startup delay via the START byte without additional state.

### Player names

Names belong to global seats 0–3, according to START/POLL's local/all masks.
After readiness, NAME_SET may write **any locally owned seat**, including
multiple local controllers on one console. It cannot impersonate a remote seat.
These are display names, not authenticated account identities. NAME_SET is a
session override and does not write NVS. Before START, setup software can use
PROFILE_SET/GET to save/read local-controller profiles 0–3 using the same
chunk layout. Only a complete valid upload writes NVS; cached retries do not
write again. These operations are rejected once START is configured.

Profiles use NVS namespace `uzenet`, blob keys `player0` through `player3`.
No Wi-Fi, UART, TLS, certificate, or stock AT setting is changed. At room
readiness, profile 0 maps to the lowest locally owned global seat, profile 1
to the next owned seat, and so on. Each name automatically queues for peer
delivery. Missing/empty profiles use `PLAYER 1` through `PLAYER 4` according
to the global seat; an NVS I/O failure reports metadata error 8.
PROFILE_GET reports a missing profile as an empty string. An explicit
zero-length PROFILE_SET restores the default name for future sessions.

Text is UTF-8, up to 24 **bytes**, with no terminator. Control characters,
embedded NUL, overlong encodings, surrogates and incomplete sequences are
rejected. A game may restrict its UI to ASCII or its available font.
Write offset 0 to start an upload, then contiguous chunks with the same seat
and total. Only a complete valid string replaces the published name. One
upload is staged at a time. `{seat,0,0}` explicitly clears that seat's name.
An accepted write means queued locally, not acknowledged by every remote ESP.
Updates are reliably propagated over direct or relay UDP; successive local
updates can coalesce while the previous immutable message is in flight.

The 98-byte AVR adapter can write **five text bytes per request** alongside
seat/offset/total, using its existing 12-byte scratch buffer. UTF-8 characters
may span upload chunks. Larger caller-owned scratch can write up to 19 bytes.
No whole-name buffer is required on AVR.

NAME_GET queries one specific global seat. Start at offset 0 and request
1–16 bytes. The ESP snapshots that name; subsequent offsets for that same
seat read the snapshot even if a remote update arrives. Starting another
offset-0 query replaces the single read snapshot. Add the returned chunk
length to the offset until it reaches total. An unknown remote name returns
WAIT; a known empty name returns OK with total 0. Remote names become known
when their owner's saved/default name arrives, or after a session override.

For example, after receiving local mask `05`, a game can independently set
seats 0 and 2. `NAME_GET(3,0,8)` asks for seat 3's first eight bytes; subsequent
queries use offsets 8 and 16 if needed. Never derive a remote seat from
console order, since a console may own more than one player.

### Automatic initial delay

Before START, optional DELAY_POLICY sets minimum delay 0–8 and simulation tick
duration 10–50 ms. Defaults are minimum 0 and 17 ms. START delay `80 | maximum`
enables negotiation. All consoles must enable it and agree on tick duration
and rollback window; allowed ranges must overlap. Fixed-delay clients do not
send negotiation traffic.

The ESP uses existing authenticated progress probes to collect at least four
RTT samples per remote console over at least one second. Round trips up to
800 ms can be measured.
Its proposal is `ceil((RTT/2 + 2*jitter)/tick_ms) + 1`, using the worst observed
peer and clamping to the common range. All consoles exchange proposals and
choose their maximum before any neutral inputs or RUN grants are issued.
RTT/2 is an estimate, not synchronized-clock measurement. A capped delay can
still stall on a poor connection. The chosen delay stays fixed during play;
the existing pacing service continues correcting clock drift.

Negotiation times out after ten seconds. Incompatible or missing peers produce
ERROR 7 instead of starting with different delays. NET_STATUS reports the
chosen delay and whether the local proposal was capped. It does not claim
that every participant's proposal was uncapped.

### Connection status

NET_STATUS results, in order:
`backend_state8, backend_error8, flags8, local_seats8, all_seats8,
missing_inputs8, direct_seats8, delay8, simulation_frame32,
worst_RTT_ms16, worst_jitter_ms16, send_errors16, input_retries16`.
Multi-byte values are little-endian. Counters saturate at 65535.
Flags: 1 negotiation pending, 2 checksum mismatch, 4 local delay proposal
capped, 8 metadata/negotiation failure. Backend states are idle 0, ticket 1,
binding 2, waiting 3, ready 4, failed 5. `backend_error` is the existing UC
error namespace; service failures are returned as ERROR 6–8 on EXCHANGE/POLL.
The missing mask combines current missing inputs (including local inputs not
yet sampled) with stale remote progress. It is not proof of a disconnected peer.

PEER_STATUS results:
`seat8, console_index8, flags8, console_seats8, last_progress_age_ms16,
RTT_ms16, jitter_ms16, reported_simulation_frame32`.
Flags: 1 direct route, 2 known remote, 4 stale progress, 8 local seat.
Console index 4 means unknown. Local-seat timing fields are zero.
These queries do not acknowledge or advance simulation.

Each ESP keeps its own RTT to every discovered remote console, including all
three remotes in a four-console match. Two seats on the same remote console
return the same connection measurements. This is not an all-to-all latency
matrix distributed to every AVR.

The measurements reuse the authenticated UDP progress request/reply packets,
normally probing each peer every 100 ms. A progress packet is 48 bytes before
UDP/IP headers. No separate ping packet type, reliable chat message or
per-input timestamp is needed. Every probe has its own nonce and the last eight
unanswered ones are kept, so each answer is matched to the probe it belongs to
even when the round trip is longer than the probe interval. RTT is smoothed with a
1/8 update; jitter is a smoothed absolute deviation with a 1/4 update.
It measures the application round trip, including ESP scheduling and any
relay path, rather than ICMP ping or Wi-Fi radio latency alone.

The AVR requests the cached result only when useful, for example once a second
in a connection display. A PEER_STATUS request/reply costs 7/20 unescaped
UART bytes including framing; escaping may add bytes. There are no unsolicited
ping reports or additional EXCHANGE bytes. Finish the current transaction
before querying. Games that do not display ping need no polling code or buffer.

RTT/jitter start at zero before a usable sample; `known remote` indicates
discovered seat ownership, not that an RTT sample has arrived. The age/stale
fields refer to last progress, not last RTT measurement. Stale progress retains
the previous timing values, and a route change takes several probes to settle
in the smoothed estimate. A display should show an unknown/stale state instead
of interpreting initial zero values as a measured zero-latency connection.

### Ready/load barriers and session termination

After loading a scene, issue BARRIER with a game-defined one-byte label (for
example character select, versus, or combat). Every console must issue it at
the same completed simulation boundary and with the same label. A console
announcing readiness early does not prevent slower consoles from reaching that
boundary. Once a console enters the barrier, it receives no new RUN grants
until every occupied seat is ready. Multiple local players announce together.
This synchronizes simulation, not the wall-clock instant of scanout.

The ESP assigns a 16-bit generation and infers the boundary from its current
frame plus any completed RUN grant. BARRIER itself does not advance/acknowledge
that grant. The reliable internal message contains generation16, label8 and
boundary32; none of these counters need live in AVR SRAM. A cached UART retry
returns the same result. With explicit polling, another BARRIER request while
waiting polls the same generation; after OK, a new request starts a new one,
even with the same label. A one-generation-ahead peer is backpressured until
the preceding readiness is consumed. Generations never wrap within a session.

Deferred BARRIER/END replies use the existing DEFER option. Keep rendering,
audio refill and UART flow control running while waiting. A load barrier times
out after 120 seconds from local arrival if network agreement is still missing.
The ESP retains completed barrier and termination results independently of
UART polling; a late read cannot turn a completed agreement into a timeout.
Prediction clients may enter only
at a confirmed boundary: no unreconciled prior steps, pending repair or
predicted current grant. Otherwise BARRIER returns BAD_REQUEST; it does not
silently discard rollback history.

END requests termination of the entire session. The ESP stops issuing new RUN
grants, broadcasts the terminal decision and acknowledges other participants
over the reliable internal lane. The initiating END returns OK after all
remote seats have announced termination and its outbound metadata is
acknowledged; pending incoming acknowledgements must also leave the queue.
Peers discover termination through their existing POLL, EXCHANGE or BARRIER
reply, with ERROR 9. An already delivered RUN remains irrevocable.

ERROR 10 reports a barrier label/boundary mismatch. ERROR 11 reports a load or
termination timeout. Termination waits at most 10 seconds for acknowledgement;
remote progress absent for over 15 seconds also initiates a timeout abort.
After a terminal result the session can never resume and further EXCHANGE
requests fail. A peer disappearing during teardown can leave another console
with a timeout instead of confirmed delivery; both still end the session.
This version does not remove seats, appoint replacement players or enable CPU
takeover. END retains the terminal endpoint for status/retry queries; the game
then exits custom mode or resets the module, as SFA2 does. Room leases still
use the existing CLOSE/LEAVE/expiry lifecycle. Reinitialize for a new match.

These operations use the existing metadata lane independently of unread
chat, and add no bytes to ordinary input exchanges. A barrier request is
7 unescaped UART bytes; END and their successful replies are 6 each.

### State checksums

Service version 2 also accepts **CHECK with just hash32** when rollback window
is zero and a RUN grant is outstanding. Its frame is implicitly that grant's
frame; the command does not acknowledge it. This saves four UART bytes and
an AVR frame counter for lockstep games. The eight-byte frame/hash form remains
available for retained checkpoints and prediction-capable games. Both forms
use the same opcode, transaction cache, comparison slots and mismatch handling.

The game supplies a 32-bit hash of its agreed deterministic state **after**
the indicated completed simulation frame. Every console must hash the same
normalized fields at the same agreed intervals; omit padding, pointers,
presentation-only data and uninitialized bytes. The ESP cannot discover or
compute a game's authoritative state. Hash collisions remain possible.

Submit after actually simulating RUN and before issuing its next EXCHANGE,
or submit a retained recent checkpoint (within 64 frames). With prediction,
only confirmed frames below the ESP's released boundary are accepted; never
submit speculative state. A repair does not make speculative hashes valid.
Four bounded slots retain incomplete comparisons; WAIT means retry later
with a new tag. Games should agree on a modest cadence, such as every 60
confirmed frames, and avoid submitting more than four unresolved checkpoints.
An already retained comparison still accepts its partner after the 64-frame
input window expires, so prolonged metadata loss cannot strand that slot.

SFA2 requests automatic delay capped at four frames, reads both saved names
into the inactive input queue, and draws a name card before character select.
Its compact CHECK covers 300 bytes of explicit AVR simulation state every
64 agreed steps using CRC-32/ISO-HDLC. Resetting these same ranges at session
entry removes dormant offline state. Rendering, audio cursors and scheduling
state are excluded. A mismatch displays DESYNC, closes the match and returns
to the title; SFA2 does not attempt rollback recovery yet.

CHECK_STATUS flags: bit 0 a checkpoint is known, bit 1 mismatch. Before a
mismatch it reports the newest checkpoint, whose received mask may still be
incomplete. On mismatch it preserves the first mismatching frame and the
first hash received for it (not necessarily the local hash). The mismatch
mask identifies disagreeing participants, not which participant is correct.
EXCHANGE then returns ERROR 6 instead of another RUN. An already delivered
RUN cannot be revoked. Recovery/restart remains a game decision; the firmware
does not transfer snapshots or silently resume inconsistent state.

### Independent metadata transport

Authenticated OOB payload byte 5 selects lane 0 for game/chat or lane 1 for
internal metadata; bytes 6–7 remain zero. Each lane has independent message
IDs, upload, receive and consumption state. Both share the existing packet
sequence/replay domain and combined one-packet-per-millisecond send allowance,
with fair scheduling. The relay allows 1,000 packets/second per sender with
an eight-packet burst for all profiles. These are ceilings, not fill timers;
idle connections do not generate extra packets.
One outgoing message and one receive slot per remote console exist per lane.
Unread chat cannot occupy the metadata slots. Gameplay remains scheduled first.

Lane 1 channel is zero; messages are HELLO `{1,flags,min,max,tick,window}`,
OFFER `{2,delay}`, NAME `{3,seat,length,text}`, and CHECK `{4,frame32,hash32}`.
The ESP consumes these internally even while AVR UART reception is paused.
The existing Room relay forwards this authenticated payload unchanged, so no
server update is needed for this addition. Participants using these services
need the new firmware; match compatibility IDs should distinguish incompatible
game/service requirements.

`tests/test_services.c` covers both routes, loss/reordering/duplicates/fallback,
four seats with multiple local players, retry safety, name snapshots, invalid
UTF-8/ownership, unread-chat isolation, delay agreement/failure, checksum slot
reuse and deliberate desync stops. The socket test additionally exercises
automatic delay, names and checkpoints through the live local Room server.

## Installer identity in AT mode

`AT+UZFW?` returns `+UZFW:4,1` and `OK` only when the custom worker and
GPIO sampler are ready. The fields are UART protocol 4 and installer identity
revision 1. This read-only query neither enters binary mode nor changes saved
configuration. GPIO0 remains the only binary-mode entry. Older custom builds
without this query are not recognized by the new UNTool installer.
# Opt-in snapshot lobby (Room profile 8)

Optional performance queries, full-duplex input batches, timed snapshots and
traffic priorities are specified in [STREAM_EXTENSIONS.md](STREAM_EXTENSIONS.md).

START uses one local seat, four total seats and width/options `0x21`.
Existing profiles 6/7 keep their original behavior. Profile 8 starts with one
human, reserves four car slots and admits late humans only at intermission.
The host owns CPU slots. A lost active human still ends the match; reconnect
and host migration are not implemented.

UART opcode 24 takes `[action, expected_epoch_le16]`: 0 reads the roster,
1 closes setup (host only), 2 marks loaded/ready, 3 marks finished.
Its OK reply adds `[active, pending, phase, ready, epoch_le16]` after tag/status.
Phases are 0=open, 1=setup, 2=race. All active humans must ready/finish.
Nonzero actions use authenticated, idempotent nonces; stale epochs fail.

Opcode 25 takes zero bytes or a 14-byte owner snapshot. Its reply adds
`[active, phase, epoch_le16]` and optionally one 14-byte snapshot.
Record kinds are car 0..3 (race), `0x80|car` (setup), `0xc0|car`
(immutable inherited setup from host), and `0x40` (immutable host config).
The module validates ownership, scopes data to the Room epoch, retains the
latest record per kind/car and sends reliable OOB channel `0xce` records
prefixed by epoch LE16. Config is delivered first. The game waits for all four
inherited records before buying upgrades. No input timeline or pacing applies
to this profile; names continue using the existing metadata lane.

For room identity `RCF1SNP2`, racing state uses replaceable stream lane 2
instead of reliable message delivery. Setup/configuration remain reliable.
Lane 2 has no message ACK or retransmission: every car keeps only its latest
state and per-car sequence number. Old epochs, wrong owners and reordered
updates are rejected. Other room identities retain the reliable format above.

RCF1 opcode 25 additionally accepts 11 or 22 argument bytes: one or two compact
car records. A compact record is `[car | lap<<2, x_low8,
x_high2 | y_low6<<2, y_high4, heading, speed, waypoint, total_le16, best_le16]`.
This preserves the existing 14-byte record losslessly (its unused byte 1 is
zero). X/Y are 0..1023, lap 0..4 and waypoint 0..236. Both records are validated
before either is stored. A steady-state reply contains tag/status followed
immediately by zero, one or two compact records (2/13/24 payload bytes).
It never waits to fill a batch. Roster/epoch remain available through opcode
24; pending setup/config records use the original opcode-25 reply layout.

The UDP stream uses existing authenticated OOB data packets, with byte 5=2,
byte 0=`0xce`, byte 1=11 or 22, bytes 2/3=epoch LE16, byte 4=destination seat
mask and bytes 6/7=zero. One or two compact records start at byte 8; remaining
padding is zero. Its packet token is a monotonic state sequence, independent
of reliable message IDs. At most one packet per peer per eight milliseconds
is sent, and newer captures replace unsent state. The driver is present in
every UART batch; host-owned CPU records rotate through the second slot.

### Full-duplex UART snapshots (opcode 38, explicit opt-in)

`SNAPSHOT_STREAM` with no arguments queries support: OK adds `[version=1,
max_records=2]`. Argument `[1]` enables streaming for a running `RCF1SNP2`
profile-8 race in phase 2; `[0]` disables it. Both use normal tagged command/
reply framing and retries. Other identities/profiles cannot enable this codec.
Old firmware returns BAD_REQUEST; clients may retain opcode-25 exchanges.
UART version 4, baud, PA7 flow control and the UDP format remain unchanged.

Once enabled, type `0x31` uploads `[epoch_le16, one_or_two_compact_records]`
without a command tag, reply or retransmission. The complete batch is checked
for record validity and ownership before either record changes. A stale epoch
is ignored. New values replace unsent values; there is no snapshot history queue.

Independently, type `0xb2` delivers `[epoch_le16, zero/one/two_compact_records]`
(payload lengths 2/13/24). An empty frame is a one-second idle heartbeat.
Payload length 3 instead means `[epoch_le16, error_code]` and stops streaming.
Backend failure, a phase/epoch change or an invalid upload generates that error
when the output slot becomes available. CRC-invalid wire packets remain ignored.
Clients should detect a missing heartbeat and reject events for old epochs.
These events never complete or alter an outstanding reliable transaction.

Platforms service at most one complete pending output frame at a time. While
PA7 pauses output, the ESP continues receiving streaming uploads and polling
the network; further network states overwrite the per-car pending values. A
normal control packet is held in one bounded packet slot until output is free,
then dispatched before another asynchronous output. Partial frames are never
interleaved. Disabling streaming before intermission leaves all configuration,
purchases, readiness and finish commands on their reliable paths. Reset/EXIT
clears the opt-in. Games which never enable it keep their existing UART behavior.

`um_snapshot()` encodes uploads using the existing 26-byte request scratch and
42-byte `UnMinimal` state, borrowed only until TX completes. Both portable C and
AVR assembly implementations support interleaved `0xb2` events. No extra AVR
receive ring, snapshot buffer or interrupt-time processing is required.

### Jump'n Bump host-authoritative stream (JB/1 opt-in)

Identity `JNBBOT01` with configuration bytes 12..15 `J B 1 0` also supports
opcode 38 mode 1 and the existing `0x31`/`0xb2` eleven-byte record envelope.
Its host owns all four world records; clients upload only their own seat's
input. Endpoint world slots 0..3 and input slots 4..7 are separate. Peer
traffic sends host state to clients and client input to the host, at most
one packet per peer per millisecond, retaining the global limiter.
RCF1's codec and ownership rules are unchanged. Older JNB rooms without the
match option retain their existing transport.

JB/1 emits an additional thirteen-byte `0xb2` payload on roster change and
once per second: `[epoch_le16, 255, active, pending, phase, ready, zeros[6]]`.
The sentinel is outside the rabbit index range. Streaming remains enabled
through admission phases to deliver roster events; gameplay records wait
until phase 2. Reliable lobby/admission messages still transfer initial state.
The client ROM codec and its validation commands are documented in
`client-programs/JumpnBump/network/STREAM.md`.

### Settle predicted simulation (opcode 27)

`SETTLE` takes no arguments. It acknowledges the current completed RUN grant
once, then waits for actual inputs for every completed tick without granting
or sampling another tick. It returns `OK` with no payload only when those
ticks are confirmed. A mismatch returns the usual `REPAIR [first,count]`;
restore and replay, then issue a new SETTLE. Repeated repairs are possible
when more actual input arrives during replay. Transaction retries remain
cached and cannot advance the frame twice. Deferred replies are supported.

Use SETTLE before irreversible screen/asset transitions and before hashing the
current state. After its OK, BARRIER is legal, and a four-byte CHECK refers to
the last completed tick (`frame - 1`). The existing lockstep CHECK form still
refers to the current RUN grant. Explicit eight-byte CHECK remains available.
SETTLE on a fresh session with no completed ticks is harmless; CHECK still
requires a completed tick. Resume with EXCHANGE after committing the change.

This command requires an endpoint build containing opcode 27; a game using it
must not be released against an older browser/ESP endpoint. It does not change
the UDP wire format, relay, Room service, or existing lockstep clients.


## Display names and compact status (28-31)

See [DISPLAY_STATUS.md](DISPLAY_STATUS.md) for the fixed ASCII formatting and polled status commands. No capability negotiation or UDP wire changes are required.


## Independent input stream (32-33)

`SERVICE_INFO` feature bit 7 advertises independent input streaming. Configure
START with zero delay and zero rollback. Use this mode for independent player
simulations that must keep running while remote input is in transit.

* `INPUT_SEND` (32): arguments are `frame_le32`, then exactly `width` bytes for
  each locally owned seat in ascending seat order. Frames begin at zero and
  must be consecutive. OK acknowledges storage in the endpoint's recovery
  window, not receipt by a peer. New inputs can be sent before older inputs
  have been acknowledged over the network. WAIT means the 64-frame window is
  full; consume available remote input and retry with a new UART transaction.
  When remote input is already complete, the OK reply also returns the same
  frame/remote-sample payload as INPUT_READ and consumes it exactly once. It
  never waits for that data. The caller must accept either OK reply length.
* `INPUT_READ` (33): no arguments. OK returns `frame_le32`, then `width` bytes
  for each remote seat, ascending. The endpoint returns the next complete
  frame and releases it exactly once. WAIT means that frame is incomplete.
  Network loss, duplication and reordering are handled by the retained input
  transport. UART retries using the same transaction tag return the cached
  reply without consuming another frame.

These commands select stream mode for the session. EXCHANGE, SETTLE and later
BARRIER calls are rejected; an initial loading barrier remains available
before streaming starts. END and ordinary metadata services remain available.
Lobby/drop-in profiles and prediction are not supported by these commands.

Ordinary Room profile 6 now accepts sample widths 1-4. Widths 3/4 use the
existing 56-byte wide-input encoding, with one sample per packet. Profile 7
retains widths 1/2 and its existing redundant history encoding. The server,
browser gateway and endpoint must all support this extension before a game
using wider samples is published. Existing narrow games retain their format.

The browser endpoint drains fresh traffic when a complete UART command arrives,
with its timer retained for retries and maintenance. It does not wait for a
video frame or a packet batch. The shared sender limits fresh traffic to one
packet per millisecond; it does not wait for an older network acknowledgement.

## Retained first failure (35)

LAST_FAILURE takes one action byte: 0 reads, 1 clears. The successful result
following tag/status is four bytes: source, reason, stage, affected seat mask.
Source zero means empty. Sources are 1 client error, 2 services error,
3 checksum mismatch (reason 6), 4 abnormal session end, 5 endpoint error,
6 UART queue/driver failure (reason 1). Other reason codes retain their source's
existing namespace. Stage records the pre-failure client state: 0 idle,
1 ticket acquisition, 2 binding, 3 waiting for players, 4 ready, 5 failed.
Mask bits select global seats 0–3; zero means unknown. A checksum disagreement
can include both local and remote seats; it does not identify which console
is wrong.

The first failure since explicit clear wins. Later cleanup errors cannot replace
it. The record survives game-mode EXIT, re-entry, and a subsequent START. It is
RAM state: module reset/browser reload/new native endpoint clears it. Ordinary
END is not a failure; checksum/barrier errors and termination timeout are.
Read and clear use normal tagged/cached transactions. Retrying a clear cannot
erase a newer failure recorded after its original response. Invalid requests
are rejected without replacing the diagnostic record. No UART message is pushed.
Finish an outstanding deferred request or leave/re-enter game mode before
querying; LAST_FAILURE does not bypass the one-transaction rule.

Cold initialization uses uc_reset. Session cleanup uses uc_restart on an already
initialized client; it erases session state and traffic secrets while retaining
only the four diagnostic bytes. Game binaries must opt into LAST_FAILURE to
show it; existing error responses retain their format.

## Bounded ready-record bursts (36-37)

BURST (36) with no arguments returns `version=1, sources=0x0f,
maximum_records=8, maximum_record_bytes=20` after tag/status. This separate
query preserves SERVICE_INFO's existing length and exhausted feature bitmap.
Old operations, framed payload limit (24), transaction cache and PA7 tail
bounds are unchanged. Updated games require an endpoint implementing these
operations; query 36 before enabling optional support in a reusable client.

A data request is `[source8, maximum_records8, record_byte_budget8, optional
submission...]`. Limits are 1..8 records and 1..20 record bytes, excluding
headers/framing. The ESP also caps the result to its existing 24-byte payload.
It returns ready data immediately, possibly less than the budget, and never
waits for a batch to fill. CRC/escape overhead is still governed by PA7; the
budget is not permission to ignore receiver free space or post-pause bytes.

| Source | Optional submission | Successful result after tag/status |
| --- | --- | --- |
| 1 replay | none | first suffix8, count8, count sets of all seat inputs |
| 2 independent input | frame32 and local seat inputs, or none | first frame32, count8, count sets of remote seat inputs |
| 3 live owner records | existing five-byte LIVE record, or none | local mask, active mask, host, phase, epoch16, count8, count records of seat/key/value32 |
| 4 snapshot | existing 14-byte SNAPSHOT, or none | active mask, phase, epoch16, count8, zero or one 14-byte snapshot |

Replay source 1 uses the immutable repair copy. It does not advance the repair
cursor or simulation. BURST_ACK (37) with `[completed_end_suffix8]` acknowledges
exactly the offered batch **after local resimulation and snapshot saves**.
Its OK has no result. The suffix must match the offered exclusive end; it is
expanded only within the retained repair. A duplicate tagged ACK is cached and
cannot advance twice. A partial repair returns to the readable state for another
burst. Old REPLAY_READ/NEXT cannot consume an outstanding burst, and a burst
cannot skip a previously offered legacy replay record. New actuals cannot alter
the frozen copy; subsequent EXCHANGE/SETTLE may report another correction.

Independent-input source 2 retains the zero-delay, zero-rollback constraints
of INPUT_SEND/READ. Ordered records stop at the first missing complete frame.
An optional submission is stored immediately; OK without result still means
successful local storage when no remote record is ready. A pure read with no
ready record returns WAIT. Returned records are consumed once with the same
transaction-cache protection as INPUT_READ. This is input receipt, not a grant
to advance shared lockstep simulation. Clients must advertise free destination
slots and validate the whole count/length before accepting a batch. A zero or
insufficient budget is rejected before submitting or consuming inputs.

Live source 3 rotates unread seat/key entries. A busy outbound slot may return
WAIT while still delivering inbound records; consume that data independently
of whether the local submission was accepted. Two six-byte records fit with
roster metadata. Snapshot source 4 keeps immutable CONFIG/setup priority and
ownership rules. Its 14-byte records fit only one per packet; existing RCF1
calls are therefore retained. Join-state chunks and normal lockstep grants
also retain their existing operations. Radio, FujiNet and other stock AT/TCP
clients require no change.

No transport state or UART rings grow on AVR. The ESP adds one byte of replay
batch state (structure alignment can increase its aggregate size). Firmware,
native emulator and browser/WASM builds must use the same portable core before
publishing clients that use these operations. No Room/UDP wire change is needed.
`tests/test_burst.c` covers layouts, bounds, gaps, immutable retry snapshots,
suffix wrap, ACK validation, live flow, and legacy snapshot interoperation.

## Cancel, leave and rejoin without resetting the module

Control type 5 (CANCEL), with no payload, interrupts the game endpoint independently
of its transaction tags, including a deferred EXCHANGE/START/BARRIER. Its reply is
control type 0x85 with one byte: 0 closing, 1 clean and ready, 2 failed. It uses the
same CRC8/escaping codec. Games finish transmitting a partial encoded request or
retry before sending CANCEL. While closing, ordinary game commands are rejected
without consuming a transaction tag; deferred replies, bursts and snapshot streams
stop. Repeat CANCEL to poll progress. Duplicate polls after ready are harmless
until the next ordinary command. Never retry CANCEL after starting a new session.

The physical adapter first drains an already submitted TLS control request, then
sends CLOSE and waits for its UNCX acknowledgment. It continues filtering partial
tickets/peer offers, preserving non-ticket stock data and erasing traffic keys.
Passive !M/00/00 beacons may be consumed while closing. A missing fence, UART I/O
failure or unavailable control tunnel cannot produce READY; the physical close
fails after three seconds. First-failure diagnostics survive successful cleanup.
The browser uses its existing authenticated room-close handshake and waits for the
same server acknowledgment, retaining the WebSocket and login.

READY resets the endpoint transaction sequence, formatting/policy settings and
session state. Configure a new session starting at tag 1; START need not itself be
tag 1 if setup/name commands precede it. The negotiated UART baud, module Wi-Fi,
credentials and PA7 game mode stay active. Game compatibility checks are unchanged.

client/un_cancel.h provides a bounded stop-time pump using existing UART rings,
a two-byte stack buffer and one reusable-session flag byte outside the game's
resettable session storage. It polls every eight VSyncs, stops within 210 VSyncs,
handles BUSY/CRC loss and finishes an encoded retry before returning success.
The local parser is parked with um_abort before the stack buffer expires.
Use um_reconnect on the next join; it initializes the parser in already-entered
mode after successful cancellation and uses the original PA7 entry otherwise.
Keep the original game-baud setting on this warm path; cold starts still negotiate
from the module's saved boot configuration. The flag is local to one client ROM
lifetime, and is not a cross-ROM or AVR-reset handoff mechanism. Failed cancellation
retains each game's existing hardware-reset recovery path. No snapshots, input
records or chat are sent after cancellation starts.

## Hardware diagnostic controls

Read-only AT/binary diagnostics, echo timing, and private seeded faults are
documented in [HARDWARE_DIAGNOSTICS.md](HARDWARE_DIAGNOSTICS.md).

## Asynchronous scores (42)

See [SCORES.md](SCORES.md) for the optional ESP-owned submission queue, cached
leaderboard, small-request AVR variants and connection-correlated TLS transport.


## Bounded streaming joins (JOIN / 26)

The existing small-snapshot contract remains available. A zero-argument JOIN
reports `[OK, 2, 16, maxLo, maxHi]`, excluding reply type/tag: streaming version
2, 16-byte reads, maximum total 65520. Query support before START; older firmware
rejects this operation.

During frozen drop-in, both sides opt in with `[0xfe, 0xff, totalLo, totalHi]`.
Total must be nonzero, a multiple of 16, and at most 65520. It cannot change
during a join. A receiver may pass total 65535 to opt in before it knows a
compressed stream's size. The first authenticated host OOB record replaces
that marker with the actual total; subsequent records must agree. Hosts must
specify an exact length. The receiver does not acknowledge early OOB records
until it has opted in. Small streams use this explicit BEGIN contract too;
the legacy small-snapshot path remains separate.

The host appends 1..16 bytes at sequential absolute offsets using the original
`[offsetLo, offsetHi, bytes...]` operation. WAIT means its 1536-byte ring is full.
The endpoint copies outgoing data into immutable reliable OOB records before
reusing storage. The receiver reads 16 bytes at its next absolute offset.
Successful reads advance the cursor; same-tag retries replay the cached reply
without consuming bytes twice. Only drained storage accepts more records.
Existing OOB authentication, epochs, retransmission and ordering remain intact.

Both sides finish with `[0xff, 0xff, totalLo, totalHi]`. The receiver must have
read/applied everything before declaring readiness. The existing joint commit
and neutral input prefix then release gameplay. This adds a read cursor, not a
larger snapshot allocation, and needs no Room wire change.

`demos/Gauntlet/tools/check_join_stream.py` covers the legacy small snapshot and
32..32528-byte streams with packet loss, backpressure, delayed opt-in/readers and
idempotent UART retries. No hardware deployment is implied.

## Zero-round-trip v6 streaming extensions

`UE_SERVICE_INFO` version `6` adds a 22nd optional argument byte `p[21]` to
`UE_START` (total request length 24 bytes including tag and opcode, fitting
`UN_BODY_MAX = 26` with zero framing change) plus six fire-and-forget /
unsolicited push opcodes that eliminate per-frame and setup round trips.
See [FIRMWARE_ARCHITECTURE.md](FIRMWARE_ARCHITECTURE.md) for byte/latency
budgets and ATmega644 exact baud tables.

### 22nd `UE_START` option byte (`p[21]`)

| Bit | Macro | Behavior |
| --- | --- | --- |
| `0x01` | `UE_START_OPT_INPUT_STREAM` | Auto-arms full-duplex `UN_INPUT_WRITE`/`UN_INPUT_FRAME` at match ready (supports `delay > 0` neutral seeding, `UR_PROFILE_READYSTART`, and `UE_BARRIER` pause/resume). Requires `window == 0`. |
| `0x02` | `UE_START_OPT_VOICE_STREAM` | Auto-opens `UN_VOICE_MODE_UZENET_SESSION` voice and pushes `UN_VOICE_FRAME` only while remote voice is active (+1 silence-end frame; 0 Hz idle). |
| `0x04` | `UE_START_OPT_NAME_PUSH` | Pushes each discovered remote peer's display name once via `UN_NAME_FRAME`. |
| `0x08` | `UE_START_OPT_INPUT_SLIM` | Same as `INPUT_STREAM` using compact 8-bit sequence framing (`UN_INPUT_SLIM_WRITE`/`UN_INPUT_SLIM_FRAME`, 2-byte/3-byte headers). Requires `window == 0`. |
| `0x10` | `UE_START_OPT_STATUS_PUSH` | Pushes `UN_STATUS_FRAME` only on phase/error change (0 Hz idle). Combined with `UE_DEFER`, internally retries `UE_NOT_READY` every 250 ms for up to 15 s while saved TLS opens. |
| `0x20` | `UE_START_OPT_JOIN_STREAM` | Enables streaming drop-in snapshots (`UN_JOIN_WRITE` / `UN_JOIN_FRAME`, up to 22 data bytes/frame, zero per-chunk replies). |
| `0x40` | `UE_START_OPT_OOB_PUSH` | Pushes incoming non-internal OOB/chat messages via `UN_OOB_FRAME` and auto-acknowledges `uo_ack` at EOF. |
| `0x80` | `UE_START_OPT_UPPERCASE_NAME` | Collapses `UE_NAME_FORMAT(UE_UPPERCASE, ' ')` directly into `UE_START`. |

### Full-duplex datagram & push opcodes (`UN_MINIMAL_STREAM_EXTENSIONS=1`)

| Opcode | Dir | Payload layout (max 24 B) | Notes |
| --- | --- | --- | --- |
| `0x34` `UN_VOICE_WRITE` | AVR → ESP | `[tx_flags:1][adpcm:0..23]` | Fire-and-forget voice uplink; piggybacked on UV3 UDP. |
| `0x35` `UN_CHECK_WRITE` | AVR → ESP | `[frame_le32:4][hash_le32:4]` | Fire-and-forget periodic state checksum (zero reply). |
| `0x36` `UN_INPUT_SLIM_WRITE` | AVR → ESP | `[consumed_lo:1][first_lo:1][pads:cnt*local]` | 2-byte header; `cnt = (n-2)/local <= 8`; signed 8-bit delta reconstruction. |
| `0x37` `UN_JOIN_WRITE` | AVR → ESP | `[offset_le16:2][data:1..22]` | Host drop-in upload (`0xFFFE` sets total, `0xFFFF` commits). |
| `0xB5` `UN_VOICE_FRAME` | ESP → AVR | `[status:1][talkers:1][adpcm:0..22]` | Pushed only while active + 1 silence-end 2-byte frame (0 Hz idle). |
| `0xB6` `UN_NAME_FRAME` | ESP → AVR | `[seat:1][len:1][chars:0..20]` | Pushed once per newly discovered remote peer. |
| `0xB7` `UN_INPUT_SLIM_FRAME` | ESP → AVR | `[flags:1][next_lo:1][base_lo:1][pads:cnt*remote]` | 3-byte header; `cnt = (n-3)/remote <= 8`; error is `[UE_ERROR, code]`. |
| `0xB8` `UN_STATUS_FRAME` | ESP → AVR | `[phase:1][src:1][reason:1][mask:1][text:0..20]` | Pushed only when `(phase,src,reason,mask)` changes (0 Hz idle). |
| `0xB9` `UN_JOIN_FRAME` | ESP → AVR | `[offset_le16:2][data:1..22]` | Joiner push (`0xFFFE` header, 22 B data chunks, `0xFFFF` EOF + auto-ready). |
| `0xBA` `UN_OOB_FRAME` | ESP → AVR | `[peer:1][chan:1][total:1][offset:1][data:1..20]` | Auto-acks `uo_ack` on final chunk. |

### `UN_SET_BAUD` warm-link flag & high-baud tiers

`UN_SET_BAUD` (`0x09`) accepts an optional 7th byte (`[0x09, baud_le32, max_batch, flags]` where `max_batch=0` keeps the automatic batch). Setting `flags & UN_SET_BAUD_FLAG_LINK_START` (`0x01`) immediately kicks off a held saved TLS connection (`un_session_link_ctrl(1)`) so TLS warms up during the AVR's baud-switch settle delay. Exact ATmega644 (`28.63636 MHz`, `U2X0=1`) high-baud macros (`UM_BAUD_115200`, `149148`, `255682`, `298295`, `357955`) and `um_set_baud_warm()` are defined in `client/un_minimal.h`.

### Live link quality, zero-RT auto-delay, wide redundancy & live spectating

- **Live link quality & direct P2P bits (`UN_INPUT_SLIM_FRAME` `p[0]`):**
  - `0x01` (`UN_SLIM_FLAG_RETRY`): upload gap/window retry requested.
  - `0x02` (`UN_SLIM_FLAG_DIRECT`): active direct P2P path (native UDP hole-punch or browser WebRTC DataChannel).
  - `0x0C` (`UN_SLIM_LQ(flags)` = `(flags >> 2) & 3`): `0` good (<45 ms RTT & <15 ms jitter), `1` fair (45–99 ms / 15–34 ms), `2` poor (>=100 ms / >=35 ms), `3` stalled/retry.
- **Zero-RT `US_AUTO_DELAY` reply byte:** When `UE_START` requests both `0x80 | max_delay` and `UE_START_OPT_INPUT_STREAM | UE_START_OPT_INPUT_SLIM`, the `UE_OK` reply appends the negotiated `delay` as an extra byte (`reply_n = 10`, total wire payload 11 bytes), eliminating a post-`START` `UE_NET_STATUS` query. Legacy 21-arg `UE_START` replies keep their original length.
- **2-frame `UR_REDUNDANT` for 3–4 byte widths:** Profile 7 (`UR_PROFILE_REDUNDANT`) accepts `width = 1..4`: narrow 1–2 byte widths carry up to 4 frames (`32 B`), while wide 3–4 byte widths carry 2 frames (`32 B`, `rl = 38`).
- **Live match spectating (`local_seats = 0`):** Profiles 6 and 7 accept `cfg[16] = 0` to attach up to 2 read-only spectators (`UR_SPECTATORS = 2`) to an existing room without claiming a player seat or affecting `claimed`/`active`/match lifetime. Spectators receive `local_mask = 0` in `UE_START`, stream all players' pads via `UN_INPUT_SLIM_FRAME`, acknowledge consumption with 2-byte `UN_INPUT_SLIM_WRITE` frames, receive room voice fanout, and are strictly blocked from sending inputs/voice/OOB.
- **Drop-in AVR helper:** `custom-firmware/client/un_easy.h` provides a single-header (~2.2 KiB Flash, zero heap) client covering warm BL6 entry, `um_set_baud_warm`, 22-byte `UM_START`, auto-delay, slim input, live link quality/direct getters, push status/names/voice/OOB, checks, and live spectating.

