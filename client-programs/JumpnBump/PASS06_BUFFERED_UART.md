# Recovery pass 06 - kernel buffered UART foundation

Pass 06 keeps the pass-05 four-rabbit deterministic link simulation and the
one-byte adaptive gameplay protocol, but corrects the UART integration for the
planned UzeNet transport.

## Stock Uzebox UART path

Direct cable gameplay no longer reads or writes the USART data register itself.
`JnbLink.c` now uses the normal kernel byte API:

- `UartReadChar()` for RX
- `UartSendChar()` for TX
- `InitUartRxBuffer()` / `InitUartTxBuffer()` when a direct-link session starts

The Makefile enables the same buffered profile used by the Catacombs link/UzeNet
work whenever `JNB_LINK_CABLE=1`:

```text
UART=2
UART_RX_BUFFER_SIZE=64
UART_TX_BUFFER_SIZE=16
```

The sizes are exposed as `JNB_UART_RX_BUFFER_SIZE` and
`JNB_UART_TX_BUFFER_SIZE`. The ordinary local build still compiles no `JnbLink.o`
and does not enable UART buffers.

This is intentionally a transport-layer correction, not a protocol expansion.
The gameplay byte remains `10tttiii` and traffic remains at most one fresh or
repair byte queued per 60 Hz field.

## TX back-pressure

The old direct-register implementation could silently discard a byte if the
hardware transmitter was not ready on exactly the field where the game tried to
send. With the kernel ring, `UartSendChar()` can still report a full queue. Pass
06 treats that as back-pressure:

- a fresh capture is committed to history only after the byte is accepted;
- `capture_frame` advances only after acceptance;
- a pending repair is cleared only after acceptance;
- simulation therefore cannot consume an input which was never queued.

This matters more once UzeNet shares the serial subsystem, because AT/control
traffic can temporarily occupy the TX ring.

## UzeNet direction

Direct UzeLink still holds the ESP8266 reset line low and runs USART0 at 9600
baud. That ownership rule is unchanged. The future UzeNet mode will enable the
ESP8266, select its required baud rate, and use the same kernel buffered byte
API. Thus no future UzeNet integration needs to replace a direct-register link
driver or introduce a second UART buffering implementation.

## Validation

Host validation now includes the real non-`JNB_HOST_TEST` UART branch against a
fake implementation of the stock Uzebox buffer API. It verifies:

- RX/TX ring initialization;
- gameplay TX passes through `UartSendChar()`;
- peer RX passes through `UartReadChar()`;
- a full TX ring cannot advance or lose a capture tick;
- transmission resumes correctly once the ring has room.

The existing two-role adaptive-lag, duplicate-repair, modulo-wrap, four-rabbit,
AI, renderer-budget and asset regressions continue to pass. Final AVR Program /
Data numbers and physical cable/UzeNet testing still require the normal Uzebox
toolchain and hardware.
