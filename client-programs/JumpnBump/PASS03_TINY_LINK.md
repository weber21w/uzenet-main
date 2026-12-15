> **Pass 06 correction:** the one-byte gameplay protocol remains, but direct
> USART data-register polling was replaced by the normal Uzebox buffered UART
> API so the future UzeNet transport can share the same serial subsystem. The
> historical no-buffer statements below describe pass 03 only.

# Recovery pass 03: tiny latency-adaptive direct link

Pass 03 adds a size-first two-console UzeLink mode. See `LINK_CABLE.md` for the
wire format and scheduler details.

Key numbers:

- 1 gameplay byte per console per 60 Hz video field: 60 bytes/sec
- 6 payload bits: tick modulo 8 + LEFT/RIGHT/JUMP
- fixed `10xxxxxx` marker; no separate packet framing
- no ACK/NACK/ping/version/sender/checksum gameplay messages
- no kernel UART software RX/TX rings; USART0 is polled directly
- 25 bytes persistent AVR link state
- 8-byte local history + 8-byte remote history
- four-field maximum capture lead (three fields additional latency above the normal one-field lead)
- one ordinary stale duplicate acts as an implicit repair request
- eight stable early-ready ticks pay back one accumulated lag field
- never executes two physics steps in one video frame
- normal local build does not link `JnbLink.o`
- link build compiles bot input AI out

For minimum flash, player role is compile-time rather than negotiated on the
wire. Build the pair with `make link-pair`; use the generated P1 and P2 ROMs on
the two consoles.

Host tests validate both role mappings, delayed-packet lag growth, gradual
recovery, maximum lead, implicit repair and invalid-byte rejection. `avr-gcc`
is not available in the assistant environment, so final AVR Program/Data deltas
and two-console hardware behavior still require the normal Uzebox tree.
