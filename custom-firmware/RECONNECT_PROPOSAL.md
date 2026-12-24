# RCF1 race recovery

The user selected these requirements:

- The race continues while the disconnected car is driven by a CPU.
- Reserve that player's seat for 15 seconds.
- A returning player can regain control during the race after a countdown.
- Host disconnections must be recoverable too.

Implemented for build 19 with matching Room, module and browser builds.
Physical hardware validation is still required. Other games do not opt in.

The Room fences the old connection and reserves
its authenticated player/seat. A surviving authoritative host takes over
the car from its latest accepted state. If the host disappears, the Room
elects and announces a replacement host, with a new authority generation;
clients reject state from the old generation. That host continues all CPU
cars and the disconnected driver's car without resetting laps or points.

A returning device must authenticate as the reserved player and receive the
current race, car, upgrades, progress, timing and authority state. After it
is caught up, a short countdown ends at a shared takeover tick. The CPU owns
the car until that tick, so there are never two owners. An arrival before the
15-second deadline can claim the reservation while catch-up/countdown finishes.
On expiry, the car remains a CPU; joining as another player follows the usual
intermission rules.

The countdown is three seconds, displayed as 3, 2, 1 in the top HUD. The
replacement host remains host when the original resumes as a driver. Room
detects two seconds of authenticated silence, then starts the 15-second grace.
Arrival within grace gets a bounded five-second catch-up and countdown. Repeated
returns or acknowledgments cannot extend those deadlines. Explicit Quit,
CLOSE or LEAVE relinquishes the seat immediately.

All four car checkpoints must exist for safe host recovery. Losing a player
during car setup ends the room safely, without using partially exchanged
purchases. Recovery requires the same running game and race epoch. A ROM reload,
console restart, or GP that already advanced to another track uses normal joining.
If everyone disappears, no console can simulate; a valid return within grace
can resume from the cached states. A finish during an outage can be recovered
at the same race's intermission, including final times and points.
Account/seat identity must not be inferred from a display name or IP address.
Reservations and authority transfers must be idempotent and generation-fenced.
The 15 seconds should start at the server's disconnect decision, with that
decision distinguished from ordinary packet jitter and transient route changes.

## Protocol and transport

Identity `RCF1SNP2`, profile 8, match option bytes 12..15 `52 43 01 00`
select recovery. Legacy RCF1, timed snapshots and other profiles stay isolated.
All recovery traffic passes through Room; direct peer routes are disabled.
Room fences car ownership with an authenticated 16-bit generation and rejects
old generations or snapshots from the wrong owner. There is no rollback.

`UR_RECOVERY_REQUEST=15` acknowledges a generation. Its data bytes are
`[1, generation_lo, generation_hi, 0, 0, 0, 0, 0]`.
`UR_RECOVERY_STATUS=0x8d` returns `[active_mask, reserved_mask, returning_mask,
host_seat, generation_lo, generation_hi, countdown_seconds, 0]`.
Both use ordinary authenticated Room control packets and replay protection.

The replaceable car lane is authenticated OOB lane 3 with 32-byte payload:
`[ce, 11, epoch_lo, epoch_hi, destination_mask, 3, generation_lo,
generation_hi, compact_car[11], zero[13]]`. Upload destination is zero;
Room sends accepted states to other bound consoles and repeats checkpoints
until acknowledged. Reliable setup lanes also carry the generation in their
reserved bytes 6..7. Outer replay counters never reset at an authority change.
Compact header bit 5 means finished. The time field is lap-start time while
unfinished and total time when finished; ordinary codecs stay strict.

The AVR keeps UART v4 operations. Recovery LOBBY replies replace pending mask
with host mask and ready mask with countdown. After all four checkpoints have
been handed to UART, the module reports membership; the next tagged LOBBY
acknowledges the ordered checkpoint and membership. No generation array was
added to AVR SRAM. Position uploads remain fire-and-forget at 57600 baud.

Only an authorized browser recovery match receives a private, random 128-bit
resume capability over its existing WebSocket. The native frontend retains its
authorization connection, Room lease, gateway keys and UDP socket for at most
17 seconds after an abrupt transport loss. A same-origin socket can reattach
and fence a half-open old socket without resetting the module, client ROM or
UART. The capability stays in the page closure: it is not logged, persisted or
put in a URL. Intentional leave, cancellation, authorization failure and expiry
invalidate it. Existing CANCEL/CLOSE fencing still handles in-flight tickets.
Room's seat deadline remains authoritative. Reloading the page loses the running
game and capability and follows normal joining.

## Validation

Room targets `test-rcf1-recovery` and `test-rcf1-recovery-game` cover grace,
countdown, authority fences, host recovery, expiry, checkpoint failure, legacy
isolation and finish during outage, using actual game/module/Room code.
The integration also drops a UART lobby reply while continuous car frames
arrive, proving that stream liveness cannot suppress transaction retries.
Browser `test_native_recovery.py` covers retained authorization, forwarding,
socket replacement, leave/reset invalidation and expiry. `test_site_recovery.js`
checks that reattachment preserves UART/module state and explicit leave resets
it. Existing frontend tests cover origins, auth denial, MAC rejection and cleanup.
