# Round-boundary admission implementation status

`include/un_round.h` and `src/un_round.c` implement the server-side admission
policy. This is not yet connected to Room datagrams or the ESP UART endpoint,
and does not enable late joining in a released game or existing wire profile.

The policy starts with one active host and three CPU seats. Authenticated Room
leases supply seat ownership; the caller must never accept a client-supplied
ownership mask. Bound newcomers remain pending. Each current participant votes
to finish with the same epoch and next-frame boundary. Only the final vote
freezes the new roster and advances the epoch. Arrivals after that cutoff wait
for the following round. Input history must be reset to the returned base,
64 frames beyond the completed round boundary, before play resumes.

The host publishes one immutable 16-byte round descriptor. Every admitted
console echoes exactly that descriptor after loading. This gate stays closed
until all active seats are ready. Descriptor contents, including score
inheritance and fresh-round initialization, remain the game's responsibility.
The coordinator supports multiple seats per authenticated console; Room must
derive each console's entire owned mask from its lease.

Active disconnects and disagreeing finish boundaries terminate the session.
Pending disconnects release their reservation. Old epochs, unauthorized votes,
changed setup bytes, and counter overflow cannot advance the state. Identical
retries do not advance a second epoch or admit a later arrival.

`tests/test_round.c` covers simultaneous admission, admission cutoff, a slow
loader, exact descriptor agreement, repeated four-seat rounds, retries,
boundary mismatch, epoch/frame exhaustion and disconnect behavior. It is run
by `tools/check_minimal.py` with and without ASan/UBSan. MegaBomber's network
test runner also runs it when given `--firmware`.

Remaining integration requires a distinct opt-in wire profile, authenticated
Room request/reply handling, recovery history and delayed-input reset, ESP
roster/descriptor delivery, and the AVR round/load/handoff state machine.
Pending consoles must not enter gameplay pacing or hold back recovery history.
Old epoch metadata must not satisfy new readiness. Existing profile 8 snapshot
lobbies and profile 9 two-seat drop-in must retain their current behavior.
