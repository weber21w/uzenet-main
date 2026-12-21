# Vendored Uzenet transport

Copied unchanged on 2026-10-22 from
`C:/uzenet-master/custom-firmware/{client,include,src}`.
`source-sha256.json` records each imported file. `LICENSE` is the source
repository's GPLv3 license. The AVR build uses `un_minimal_avr.S`; host tests
use its portable reference, `un_minimal.c`, with `un_wire.c`.

The transport owns framing, CRC, PA7 entry/flow and transaction tags.
MegaBomber's bounded UART adapter and game policy are in `../test_client.h`.
The upstream `un_uart_avr.c` adapter is not used: this game services its own
UART rings in the cycle-counted video/audio assembly.
