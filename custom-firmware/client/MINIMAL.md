# Minimal AVR client for UART v4

For Uzebox, compile `un_minimal_avr.S` and include `un_minimal.h`. The assembly
implementation binds PA7 directly and only needs the nonblocking `um_write`
hook. It includes its own shared CRC/parser; `src/un_wire.c` is not required.
The public API and wire protocol are unchanged. The portable reference uses
`un_minimal.c` plus `src/un_wire.c`; compile exactly one implementation.
The current game contract is [PROTOCOL_V4.md](../PROTOCOL_V4.md). One transport
handles setup, exchanges, chat and replay; v3 clients are historical fixtures.

## Simple or controlled integration

Use `un_pad.h` / `un_pad.c` for the simple lockstep policy. It adds exactly
three bytes (`UnPad`) to the transport/rings below. It handles entry,
START, deferred readiness, matching reply validation and a 250 ms retry
timer. It supports one to four seats, one or two opaque bytes per seat,
multiple local seats, and zero to eight frames of input delay. Its rollback
window must be zero.

The application supplies time, initializes and services UART, and calls
`ump_poll()` frequently. Pass each complete `um_uart_read()` record to
`ump_accept()` before reading another byte. Stop consuming the decoded receive
buffer while `UMP_ROOM` or `UMP_RUN` is held. On ROOM, read the assignment and
seed, finish any pending START serialization, then submit the first local
sample with `ump_exchange()`. On RUN, simulate exactly once with **all**
returned inputs, including the delayed local input. Call `ump_exchange()`
only after that step and any required asset loading are complete. A zero
return means the encoder is still finishing: poll and retry this call without
simulating again. The retained request body makes UART retries idempotent.

For chat interleaving, explicit WAIT polling or prediction/replay, use `um_*`
directly. Clear START's `UM_DEFER` flag when you need the transaction slot back
after WAIT. The transport and wire format are identical; no extra mode parser
or second protocol is linked. SFA2's `fifo_display/network.c` is the concrete
simple integration, with scanline UART service in `network_uart.inc`.

Optional status, names and state-checksum requests also use `um_*`; they need
no new transport state or RX buffer. `UM_NAME_SET` takes seat/offset/total and
up to five text bytes with the 98-byte adapter. `UM_NAME_GET` takes
seat/offset/maximum, returning up to 16 text bytes from an ESP-held snapshot.
Start each read at offset zero. Names support any locally owned player seat,
up to 24 UTF-8 bytes each, and are propagated by the ESP independently of chat.
See the exact results and lifetime rules in
[PROTOCOL_V4.md](../PROTOCOL_V4.md#optional-session-services).

The simple wrapper accepts `UM_AUTO_DELAY | maximum` in START's delay byte.
For a different minimum or tick duration, send `UM_DELAY_POLICY` before START
using the controlled API. Automatic delay adds no wrapper state; it extends
the ordinary readiness wait. SFA2 now uses a small game-specific policy over
this same transport: automatic delay capped at four frames, saved player-name
queries before selection, and a four-byte checksum every 64 agreed steps.
The compact checksum refers to the current lockstep grant, so the AVR needs
no 32-bit network frame counter. Name text temporarily borrows the inactive
input queue; the three-byte policy and 98-byte transport allocation are unchanged.
PROFILE_SET/GET let setup software persist local-controller names before START.

The ESP handles matchmaking, authenticated direct/relay routing, recovery,
redundancy, pacing, delayed input latching, prediction comparisons and OOB
cursors. The AVR owns simulation, snapshots, rollback replay, display/audio
side effects and safe receive-space signaling. This is the boundary: the ESP
cannot roll back arbitrary AVR code or discover which game state must be saved.

The 2026-11-17/18 hardware bench verified 60.006 input exchanges per second
using deferred replies and one frame of input delay at 223722 baud, with 224
rendered lines and active inline mixing. Each policy trial checked 600 exact
inputs, delayed-input hashes, UART framing and simultaneous video sync. The
software opponent ran at 60 Hz and retried WAIT without waiting another full
frame. With that same opponent, zero-delay explicit polling reached 43.598 FPS
and zero-delay deferred exchanges reached 55.645 FPS. These are bounded LAN
measurements of the input path; full game CPU load and WAN timing remain to be
qualified. See BootloaderUzenet's `game-policy-qualification` evidence.

The push workload also requests complete EXCHANGE replies, so its extra
notifications and credit transactions are additional traffic. It measured
57.108/57.744 FPS at one/two frames of delay. In the two-frame trace, 28 of 29
RUN intervals over 25 ms contained a credit-refill request. Scheduling credit
refills after a completed RUN, before the next VSync wait, was tested in rig2821:
one-frame push measured56.830FPS, with no improvement over57.108. Credit starts
remained about13.5ms after RUN on the wire. No production scheduling change is
recommended from this result. Two-frame follow-ups were not fully qualified
because analyzerD1 stopped observing RX; independent scope/AVR checks passed.
See `game-credit-qualification` for the retained failure and recovery evidence.

The smaller adapter is `un_uart_avr.c` / `un_uart_avr.h`. Compile it with
`un_minimal_avr.S`; it supplies `um_write` and reserves exactly **98 bytes**:

| Storage | Bytes |
| --- | ---: |
| Transport state, including the full decoded receive record | 42 |
| RX ring (unchanged; 31 usable slots) | 32 |
| TX ring (7 usable slots) | 8 |
| Four ring indices | 4 |
| Ordinary request body, including framing/CRC | 12 |
| Total | **98** |

`um_uart_request(op,args,n)` accepts up to eight argument bytes. This covers
four two-byte local pads; outgoing chat uses chunks of at most eight bytes.
Larger commands use the same `um_request` API with caller-owned storage.
START needs a **25-byte borrowed setup workspace**, retained until both
`serial.pending` and `serial.length` are zero. Reuse existing workspace only
when its other owner is inactive for that entire interval. A local 25-byte
array would add to peak stack; this profile does not make that cost disappear.
The synthetic size caller receives time/input/workspace as arguments instead
of allocating the older probe's five artificial global bytes.

Call `um_uart_rx` from the serialized receive producer; call `um_uart_flow`
when the foreground frees space. Dequeue with `um_uart_read`, handling a
completed record before consuming another byte. UART initialization and TX
dequeue/HSYNC service remain application responsibilities. There is no extra
encoded packet buffer and no change to the PA7 trailing-byte contract.

## Earlier retention-only measurements

The following measurements predate the integrated SFA2 client. Current
integration evidence is in SFA2's `build/network-client/results.json`; it also
accounts for the UART kernel, game glue and the three-byte policy wrapper.

Run `python3 tools/check_compact_avr.py --sfa2 /mnt/c/uzebox-master/demos/SFA2`.
The compact adapter passes 4,874 request/retry/borrowed-lifetime comparisons
and 18,496 ring/flow cases on AVR instructions. After SFA2's combat stack
optimization, the retained link uses **61,076 flash / 3,830 static SRAM**:
increments of **1,038 / 98**, leaving **364 flash bytes / 266 stack bytes**.
This includes the synthetic all-opcode caller; it is not the bare transport
size. The flash increment is 14 bytes above 1 KiB.

Both final SFA2 links observed **191 bytes of peak combat stack**, including
video/audio interrupts, across all 15 enabled fighters and 36 scenario groups.
The ordinary game has 173 bytes free at that peak; reserving this adapter
leaves **75 bytes**, up from 49 before the latest pass. The earlier
unoptimized game peaked at 322 bytes and its
98-byte reservation overflowed; that result is now historical.

**At that retention-only milestone, UART/game networking was unintegrated.** Its
stack/code requirements still have to fit inside the remaining margin and be
measured with the real service enabled. These emulator results are observed
peaks, not a proof of every reachable path or physical UART timing. The 32-byte
RX buffer and borrowed START lifetime contract remain unchanged.

SFA2's `tools/build_stack_probe_emulator.py` and `tools/check_network_stack.py`
measure committed SP per AVR instruction without adding emulated cycles;
a known-depth fixture excludes partial SPH/SPL writes. Final game and retained
client reports are `build/network-stack/headroom-game-stack.json` and
`headroom-compact-stack.json`; the combined evidence is
`build/stack-headroom/results.json`. The published offline ROM includes
the optimization, while the retained-client ROM remains a diagnostic build.

The following 125-byte measurements describe the preceding larger-buffer probe.

Provide nonblocking `um_write(byte)` (1 accepted, 0 full). The C reference also
needs open-drain `um_drive(low)` and actual pin read `um_pin()`. Reuse the game's
UART rings and ISR/HSYNC service. `tests/avr_minimal_probe.c` demonstrates
integration points and measures separate 32-byte RX/16-byte TX rings; it is not
a complete ROM. The assembly follows the AVR C ABI, preserves r1 and call-saved
registers, and leaves interrupt enable unchanged. A hand-written ISR must save
call-clobbered registers as for any C call. The header checks assembly layout
and protocol constants at compile time.

Call `um_start` once with a monotonic millisecond count, conservative automatic
ESP tail bound and separate AVR hardware reserve. `um_poll` advances entry and
queues at most its byte budget. During entry call it at least every 20 ms to
observe both ACK edges. It qualifies high for 100 ms, asserts about 33 ms, checks
for an overlong pulse, observes both ACK edges, validates ENTERED v4's flow
contract, and fails after two seconds. It does not configure the baud or module.

Each RX producer call must store its byte and call `um_flow(free_slots)`. Pause
at `free <= tail + hardware`; resume above that sum plus one. Continue receiving
the reserved tail after pause. The foreground free-space check/READY transition
must be serialized with the producer. The probe saves/restores SREG around just
this short decision, never parsing, waiting or rendering. Abort on overrun with
`um_abort`. After fault/reset, release PA7 before PD3 reset and clear old local
queues; do not try to resume guessed session state.

For a request, supply a writable `arguments + 4` byte buffer (26 bytes suffices
for all commands). Put the operation in `body[2]` and arguments at `body[3]`,
then call `um_request(s,body,argument_count)`. It fills framing type, tag and CRC
and borrows the buffer. Polling transmits/escapes directly from this body through
the existing TX ring; there is no second 54-byte encoded frame buffer. Keep it
unchanged until a reply is accepted AND `s->length == 0`: an older retry may still
be finishing transmission after its response arrives.

Feed dequeued bytes into `um_byte`. A positive return leaves the decoded record
in `s->rx.data` until another byte is fed. Replies have type `b1`, the matching
tag, then status at index 2. The transport checks CRC/framing and tag, and
automatically clears pending; the caller checks the operation's expected status
and result length before accessing fields. Duplicate replies are ignored.
Optional `b0` actual-input push records are returned separately without clearing
pending or granting RUN. An unexpected ENTERED faults the transport.

Use `um_retry` only for a missing/corrupt reply to the current request. It
rewinds the retained body with the same tag. No retry timer is imposed on games,
especially while reception is deliberately paused. A successfully received WAIT
is polled using a new request/tag. `um_request` refuses a new command until both
the old response has been accepted and any partial transmission has finished.

The ESP owns full input counters, delayed input latching, RUN/WAIT, prediction
comparison and message cursors. The AVR still checks RUN, restores game snapshots
on REPAIR, executes replay commands without presentation side effects, and
explicitly acknowledges displayed chat chunks. Request serialization alone is
not a complete game networking integration.

`tools/check_minimal.py` records current flash/static RAM in
`build/minimal-client-size.json`. The comparison includes rings, a full-size
request buffer, PA7 entry/flow and synthetic caller glue. It excludes UART
register initialization, the real game/ISR, snapshot storage and peak stack.

Measured with AVR GCC 5.4.0:

| Measurement | Flash | Static SRAM |
| --- | ---: | ---: |
| Previous complete C probe, before this optimization | 1,480 | 125 |
| Complete assembly probe, identical compiler flags | 1,166 | 125 |
| Complete assembly probe, SFA2 compiler flags | 1,138 | 125 |
| Increment when retaining the entire probe in SFA2 | **1,002** | **125** |

The assembly object itself is 692 bytes, including entry, flow, CRC/framing,
retries and receive validation. No capability was removed. The total probe's
125 bytes of static SRAM include 42 bytes of transport state, 48 bytes of rings,
26 bytes of request scratch, four ring indices and five synthetic caller bytes.
The ring adapter also caches locally owned indices to avoid repeated volatile
loads; producer/foreground serialization rules above still apply.

The game-link measurement shares SFA2's existing startup/vector code. It
reproduces the current game binary byte for byte, then retains all probe code
and buffers via a separate, **uncalled** entry point. Flash increases from
60,364 to 61,366 bytes, leaving **74 bytes** below the 61,440-byte application
limit. Static SRAM becomes 3,857 bytes, leaving 239 bytes for stack. This is a
size trial, not a network-enabled game: UART kernel service is still disabled,
and actual input/session glue, snapshots and replay are not implemented in SFA2.
More flash savings and a runtime stack check are needed for that integration.

Run the actual AVR instruction tests and repeat the optional game-link trial:

```sh
python3 tools/check_minimal_avr.py --sfa2 /mnt/c/uzebox-master/demos/SFA2
```

`build/minimal-avr-validation.json` records matched C/assembly builds, 819,113
state/output comparisons against the C reference, 18,688 UART ring cases, and
the SFA2 link trial. Tests cover every payload length/byte value, transaction
tag wrap, escape/CRC faults, retry responses arriving during transmission,
timer rollover/boundaries, every entry tail/reserve combination, entry-field
validation, PA7 hysteresis and accepting the full reserved tail. AVR-GDB's CPU
simulator uses memory-backed I/O; electrical PA7/UART timing still needs hardware
testing. Neither the published ROM nor the ESP firmware is changed by this tool.

## Bounded ready-record bursts

`UM_BURST` (36) and `UM_BURST_ACK` (37) use the same transport and scratch space.
An empty BURST request discovers version, source bitmap, maximum record count
and maximum data budget. Data requests contain source, maximum records and
record-byte budget, followed by an optional submission. Constants for replay,
independent input, live owner records and snapshots are in `un_minimal.h`.
See [the layouts and acknowledgement rules](../PROTOCOL_V4.md#bounded-ready-record-bursts-36-37).

Cap requests by free game queue slots as well as bytes. Validate the complete
reply count/length before storing records. A replay reply can be processed in
place in `rx.data`; do not feed another record or issue a new request until
every offered frame has been simulated and its snapshot saved. Then ACK the
exclusive end suffix. Retain the ACK request for ordinary tagged retries.
Independent-input receipt and live owner updates do not grant lockstep ticks.
Live WAIT can still carry inbound records when only its outgoing slot is busy.

No transport structure, codec payload limit, PA7 reserve or UART ring changes
are required. The migrated FrogFeast, ColumnsUzenet and Zombienator clients
provide examples of the three useful multi-record paths. Existing operations
remain supported for other clients.

## Leaving and joining again

Include un_cancel.h after un_uart_avr.h when using UnUart, or after un_minimal.h
for kernel UART rings. During foreground shutdown use UM_CANCEL_UART(&un_uart),
UM_CANCEL_KERNEL(&serial, usable_rx_capacity), or UM_CANCEL_WAIT with the game's
existing ring/clock/wait expressions. The raw-ring form must reserve the ring's
unused sentinel byte when its implementation requires one. Keep the UART producer
active during the bounded pump; only the helper consumes incoming bytes.

The helper preserves complete encoded retries, retries CANCEL after BUSY/lost
ACKs, and reports success only after the server-close fence. It parks the AVR
parser before its two-byte stack buffer expires. Leave the ESP running on success;
on failure perform the existing hardware reset with GPIO0 released. Replace the
next um_start call with um_reconnect, preserving the negotiated game baud and
skipping the cold AT/bootstrap only after successful cancellation. The one-byte
reuse flag is outside resettable game session storage and is consumed by rejoin.
It does not survive a cartridge/AVR restart. A transport already in UM_FAULT uses
hardware recovery; a game-level failure should pause flow while retaining a
healthy UM_READY transport so shutdown can attempt cancellation.

The low-level um_cancel(s, body) API accepts a caller-owned two-byte buffer only
when the prior encoded request/retry has finished transmitting. It supersedes a
pending tagged response. um_byte returns length 2 for CRC-valid CANCEL replies;
status 0 means busy, 1 resets the next tag to 1, and 2 means cleanup failed.
Keep polling/draining until a successful response and length==0 before reusing
request storage. The buffered game helper automates this sequence.
