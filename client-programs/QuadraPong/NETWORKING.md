# Defensive ball authority protocol

The active game uses UART-v4's existing reliable message service on ordinary
profile 6. START requests four seats, one/two local controllers, width two,
zero delay and zero rollback window. No shared EXCHANGE timeline is used.
ROM ID `QPONG002` and the generated compatibility hash isolate this protocol
from the earlier rollback build.

## Input and contact fairness

Local movement is sampled independently of UART completion. Joypads and SNES
mice share a four-pixel-per-field cap; a mouse retains signed proportional
movement below that cap. Received paddle positions must stay within their lane,
obey the elapsed sender-tick speed bound, and belong to the authenticated source
mask. Remote records cannot move a locally controlled paddle or increase lives.
Paddles span 16 pixels along their movement axis and eight pixels across it.
All four goal openings span 96 pixels. Paddle leading-edge axis ranges are
48–128 for left/right sides and 80–160 for top/bottom sides, giving every side
80 pixels of travel. Drawing, collision and flight forecasts share `Arena.h`.
The reach envelope uses the full 16-pixel span. The generated
compatibility fingerprint separates this geometry from earlier ROMs.

The authority for an approaching ball resolves its defender's contact against
that console's current paddle. Two pixels of overlap slop and a two-tick late
approach margin handle small uncertainties. A late unseen flight is not replayed
through an already elapsed local contact and scored as a surprise goal. It is
held just before the contact plane, providing only a short remaining approach;
a paddle far away still cannot reach it within the shared speed limit.

The approach margin alone is insufficient: a delayed handoff could otherwise
give a distant paddle the entire network delay to move into position. Protocol
4 retains 512 fields of local paddle axes in SPI RAM. A moving OFFER
contains the original flight's forecast arrival time, capped at 32 fields (by
then every legal paddle position is reachable). At contact, the ball must lie
inside the reach envelope from the defender's axis at that flight's original
timestamp, at four pixels per field plus the two-field margin and overlap slop.
The current local paddle must also overlap the ball. Moving across the lane
while delivery is stalled cannot manufacture a save on a short original flight.
Expired history cannot grant a contact. A successful save ends that historical
flight's restriction.

Origin timestamps use the existing peer clock estimate; before an echo sample,
the common zero-tick match origin is used. This retains the stated small grace
and trusted-console boundaries rather than promising exact fairness under
arbitrary clock uncertainty or malicious contact/forecast reports.

Once a defensive contact has produced the next flight, obsolete proposals
cannot undo it. This deliberately favors the defender in ambiguous late
cases; it does not claim perfect simultaneous agreement at arbitrary latency.

## Ball ownership

Each ball has a wrapping 16-bit epoch, current global owner seat and normal,
offer or awaiting-state phase. Static-wall ray forecasting finds the next
threatened lane after a velocity change. It looks through one future static
wall bounce, with at most one ray forecast per field and rotating ball priority;
subsequent actual wall bounces can refine a forecast. Stationary balls and new
spawn scheduling belong to seat zero's console.

The old owner publishes an immutable OFFER containing the successor seat,
next epoch, flight position/velocity, timer and source tick. It stops deciding
contacts for that ball. The nominated console accepts the offer and becomes
its sole contact authority. Other consoles predict visuals from the same flight.
No client grants itself a foreign ball without the preceding authenticated
owner's proposal. Two seats on the same console can transfer internally because
the source is authenticated for both seats.

Every batch acknowledges the known epoch of each ball. A proposer retains its
old offer even after observing its successor's state, until all four seats
have acknowledged that epoch. This is necessary because acknowledgement from
the successor alone does not prove the other consoles saw the handoff.
A new transfer waits for global acknowledgement of its current epoch. A bounded
pending slot handles successor state arriving before the matching proposal.
Repeated offers and stale state are idempotent; half-range sequence comparisons
handle ordinary epoch/tick wrapping. Match cleanup fences old packet history.

Pending ownership can hold a ball before another player's contact plane. It
never invents that player's miss, freezes their controls, or gives two consoles
simultaneous authority. Disconnects end the match rather than guessing an owner.

## Time, prediction and work budget

Batches carry sender ticks and rotating echo timestamps. Clients estimate peer
clock offsets from bounded round-trip samples. Ball records contain a timestamp
for their simulated position, including any remaining catch-up debt.
An echo is advertised only after that peer has actually sent a received batch;
zero-filled clock storage is never treated as a real timestamp exchange.

Incoming state starts a bounded per-ball resimulation toward the current tick.
Only four extra flight steps are processed per field across all balls, with
rotating priority. Correction work cannot monopolize the foreground with an
unbounded replay loop. It does not resolve historical paddle contacts or goals.
Remote contact planes hold until an authoritative outcome arrives; remote
paddle visuals can lag and interpolate independently.

This is local control plus per-ball state reconciliation, not whole-world
rollback. The former snapshot code remains in regression fixtures only. Input
edges, local contacts and winner decisions are not silently rolled back
by a delayed unrelated paddle update.

## Wire format and storage

The existing message payload limit is 128 bytes. A packed batch has:

- 21-byte header: protocol version, player/ball counts, winner, sender tick,
  one clock echo, four acknowledged ball epochs, cosmetic sound event ID/sequence;
- one 3-byte paddle record per locally owned seat;
- up to four 18-byte ball or retained-offer records.

For an active moving OFFER, bit 15 of its timer word marks a forecast arrival
duration in the low bits (0–32 fields); reception restores the active timer to
one. Normal records retain their ordinary timer. This keeps the message bound
unchanged. The duration is retained with the immutable offer, independently of
later local flight forecasts.

Two local seats and four ball records occupy 99 bytes. Complete immutable TX
and assembled RX capsules live at SPI bank-zero `0x1000` and `0x1080`.
Ownership, pending records, clocks, peer samples, retained offers use the separate `0x2000`–`0x2627` region. There is no SD data
file. Paddle history occupies `0x2800`–`0x33ff`; reach envelopes and retained
arrival durations use `0x3500`–`0x3547`. Source masks, exact sizes, offsets,
ranges, monotonic life counts and
movement limits are checked before accepting records. Invalid records fail the
session rather than granting a contact or score.

The adapter borrows its completed transaction buffer as callback scratch only
after both reply acceptance and encoder completion. It keeps one tagged request
at a time. Retries reuse exact request bytes. Messages are assembled fully before
the game sees them, and NEXT explicitly releases the received ESP-side message.

The firmware's CHAT_STATUS reports delivery to remote ESP queues, **not remote
application consumption**. Therefore it is not sufficient to finalize a winner.
Seat zero first broadcasts the winner and waits for that winner to be echoed by
all authenticated participants. Only then does it drain its final outgoing
message and cancel the session. Other consoles keep servicing messages until
that close, displaying the already agreed winner afterward.

## Automatic serves and sound

The first ball and every scored ball wait 60 simulation updates before serving
without a button. Initial extra balls are staged; stationary scheduling belongs
to seat zero and moving flights follow the same defensive handoff rules. Each
new serve chooses an alive side and a small tangential velocity.

The sender's latest sound ID and wrapping event sequence travel in the header.
Only a fresh source tick with a different sound sequence can schedule remote
playback. Repeated or stale capsules cannot restart a sound. Remote playback
never emits a new event; sound state is outside the physics snapshot. Local
contacts schedule their sound at contact and replay suppresses cosmetic events.
The latest-event scheme can skip intermediate remote effects during heavy
traffic; physics, score and ownership acknowledgements remain independent.

## Boundaries and evidence

The game validates legal source ownership and bounded movement but trusts the
participating consoles' contact reports. It is not a hardened anti-cheat server.
There is no late join or owner migration. Long outages can hold flights and
ultimately end the match. A hardware test is still needed for physical mouse
models, GPIO/UART timing, four-console startup and Wi-Fi latency.

Host tests exercise source/epoch fencing, two local seats, close and unreachable
late contacts, duplicate proposals, loss/reordering and score convergence.
The actual firmware's reliable-message implementation is exercised separately
against the production adapter. AVR/SPI tests cover the compiled receive,
forecast, handoff and input paths with video interrupts and stack telemetry.

`tests/run_four_emulators.py` launches four separate production-ROM processes
per match, with two serial joypads and two serial mice. A private emulator hook
feeds controller packets at the hardware latch and connects timed UART TX/RX
to the actual firmware endpoint. The carrier uses authenticated datagrams with
deterministic delay, jitter, loss, duplicates and reordering. Controlled initial
positions test all four lanes, both immediate reaction and movement during a
delayed handoff, and obsolete offers consumed after a local save. A moving
four-ball soak also drops all carrier traffic for 1.7 seconds and checks local
movement independently. Contact fixtures freeze physics after 30 fields of the
saved outgoing segment, isolating obsolete updates from a genuine later return
flight. Soaks freeze physics after the measured window so score and ownership
convergence have a finite target; UART and application acknowledgements continue.
The debugger samples after each completed update/draw so tick stamps and paddle
axes describe the same simulation step. Joypad response checks use those ticks;
mouse checks retain a one-poll tolerance. A ROM counter compares actual vsync
fields and detects skipped updates independently of debugger snapshot timing.
The main loop takes matching double reads of the kernel's two-byte field counter
so byte rollover cannot fabricate a backward or additional tick.
The fixture substitutes Room membership and marks
an established UART session, so it does not test public matchmaking, cold ESP
bootstrap or physical Wi-Fi/controller timing.
The test carrier services one datagram per endpoint per video field, deliberately
adding bounded backpressure. It is not a measurement of firmware throughput or
Internet update latency.
