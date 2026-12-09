# Nonblocking AVR serial transport

`un_serial.c` is the optional transport beneath a game's CONFIG/PLAY/TICK/OOB state machine. It provides PA7 entry, framed receive parsing, incremental transmission, one outstanding request, explicit immutable retries, and readiness based on available receive space. It does not predict inputs, choose network settings, start matches, advance gameplay, or display chat. Existing stateless helpers remain available; do not mix their direct `un_send` output with an active incremental request.

Compile `client/un_serial.c` and `src/un_wire.c` with `include/` and `client/` on the include path. Provide three board hooks:

| Hook | Contract |
| --- | --- |
| `un_serial_drive(low)` | Low asserts PA7 open drain; zero releases it without an AVR pull-up. Preserve other port bits. |
| `un_serial_pin_high()` | Sample the actual pin, including the ESP's open-drain ACK. |
| `un_serial_write(byte)` | Queue one byte and return 1, or return 0 immediately if the TX ring is full. Never wait for space. |

`tests/avr_serial_probe.c` shows the ring/PA7 adapter and its synchronization. It is a compile/size probe, not a complete Uzebox ROM or a replacement interrupt handler. The SFA2 mixer already owns fixed-cycle UART service; integrating there requires measuring its extra instructions and scanout/audio deadlines.

## Entry and service

Start after normal ESP boot, provisioning and saved UART setup. For network configuration, the module must already be in its saved mutual-TLS transparent Room connection. Begin with fresh local RX/TX state, not a guessed continuation of another game's custom session.

Call `un_serial_start(&link, now_ms, wire_tail, hardware_reserve)`. `wire_tail` is the automatic firmware bound for the actual ESP baud or a conservative upper bound, such as `UN_PA7_RX_TAIL_RESERVE(116000UL)` for a provisioned rate known to be below 116,000 baud. `hardware_reserve` additionally covers bytes already in the AVR UART/ISR when it pauses. The reference probe budgets two hardware bytes. This call does not configure or change either device's UART baud.

Call `un_serial_poll(&link, now_ms, tx_budget)` regularly using an existing monotonic millisecond counter, with at most 20 ms between calls during entry. It qualifies high for 100 ms, asserts a roughly 33-ms pulse, observes both ESP ACK edges, validates ENTERED v3/capabilities, sends FLOW_INFO, and verifies that the reported tail fits the reserved budget. `US_READY` means the serial transport is ready, not that a UDP match has started. The 16-bit timer supports wrap during entry. An overlong pulse, missing ACK, invalid handshake or incompatible tail fails with PA7 released; the startup timeout is two seconds. Video/audio work can continue between polls.

The board owns the RX and TX rings. For each received byte, the producer must update its RX ring and call `un_serial_flow(&link, free_slots)`. Pause occurs at `free_slots <= wire_tail + hardware_reserve`; resume requires strictly more than that sum plus one. Usable ring capacity must therefore exceed the sum plus one. A conventional ring that sacrifices one slot needs its physical size to exceed the sum plus two. For example, with two hardware bytes reserved, the modeled tests cover a 16-byte ring at 9600, 32 at 115200, and 64 at the maximum 55-byte wire tail.

Foreground also calls `un_serial_flow` after consuming RX bytes, serialized with the RX producer. Otherwise an interrupt could pause reception between a foreground free-space check and its READY assertion. The AVR probe uses a brief saved-SREG critical section only around that decision; it never waits inside it. Do not wrap packet parsing, transmission, rendering or networking in an interrupt-disabled region. The fixed-cycle SFA2 integration is still pending.

Feed each dequeued byte through `un_serial_byte`. A positive return is the type-plus-payload length in `link.rx.data`; validate or copy the needed fields before feeding another byte. Handshake replies are consumed internally. Any later ENTERED event is an unexpected session restart and fails explicitly. Notify a detected RX overrun with `un_serial_abort(..., US_RX_OVERFLOW)`; never silently overwrite old bytes. Bytes already admitted after PAUSE must still be received and accounted for. No timing deadline is assumed for that tail.

## Requests, retries and OOB

`un_serial_request(&link, opcode, payload, length)` borrows a stable RAM payload rather than copying a complete encoded frame. Each poll queues at most `tx_budget` bytes, stopping immediately on a full TX ring. Escape prefixes, escaped bytes and CRC can each span separate calls. Keep the payload alive and unchanged until the validated response has been accepted and any partial retry has finished encoding.

Only one request can be outstanding. The transport returns decoded records but deliberately does not declare a transaction complete based on opcode alone. The game checks length and request-specific fields: frame suffix for TICK/READ, upload ID/progress for OOB_WRITE, source/message ID/offset for OOB_READ, and source/message ID for OOB_ACK. Delayed duplicate replies must not advance a new frame or consume another message. These checks are game/session policy, beyond this byte transport.

After validation call `un_serial_complete`. It returns zero if an identical retry is still being encoded; retain the payload and successful-result bookkeeping until encoding ends, then complete. Starting a different command while another request or partial encoded frame remains is rejected. Do not call the stateless `UnGame*`/`UnOob*` send helpers concurrently; submit their documented payload layouts through this request API instead.

Retries are explicit with `un_serial_retry`; there is no timer that could flood a deliberately paused receiver. The same borrowed payload and opcode are re-encoded. PULL and EXIT are rejected by retry because their legacy/ownership semantics are not safely repeatable. A retry still needs a valid current-session request; discard pending transaction state on reset, failure or a successful completion. UART corruption and a lost response must never be treated as permission to simulate. Choosing when to retry or fail is the caller's responsibility.

Normal game records retain bit 7 RUN and bit 6 OOB pending. Mask actual input seats with `0x0f`. READ and OOB operations never grant a simulation step. Read OOB at convenient times, store/use the chunks, then explicitly ACK the whole message. Keep OOB consumption/display outside rollback replay. The receive parser is reused for game and OOB replies; an entire text message need not reside in AVR RAM.

On a fault, the library releases PA7 and stops new transmission. Board-owned queued/hardware bytes may remain. Recover through the board's explicit reset/session procedure with PA7 released and local queues reset; do not pulse GPIO0 hoping to re-enter a module that is still in custom mode. A successful EXIT likewise requires the board to hand UART ownership back to ordinary AT/TCP reception. The transport does not drive PD3 or change provisioning.

## Measured scope

Run `python3 tools/check_serial_client.py` in the existing WSL toolchain. The checks compare 6,400 incremental encodings to the established codec, exercise 162 slow-consumer schedules with complete pause tails, and connect the actual AVR transport to the ESP UART session/game/OOB handlers. The integration uses a four-byte TX ring and 32-byte RX ring, covers WAIT/RUN, and corrupts/retries a chat reply without losing it. Both native test programs also run under ASan/UBSan.

With AVR GCC `-Os`/LTO, the TICK-oriented probe uses 1,554 bytes flash and 109 bytes static SRAM. The general opcode/length probe uses 1,570 bytes flash and 128 bytes SRAM, including 24 bytes of caller-owned request scratch. Both include a 47-byte transport state (the existing parser is part of it), a 32-byte RX ring, a 16-byte TX ring, board glue and synthetic caller variables. Neither is a complete game networking client. There is no additional 54-byte encoded TX buffer. Peak stack, ISR cycles and physical UART timing remain unmeasured. See `build/serial-client-validation.json` for source/image fingerprints and exact exclusions.

The current SFA2 ROM remains unchanged. Its existing free flash is smaller than these complete probes, so further flash savings and cycle/RAM measurements are required before enabling the client in the release game.
