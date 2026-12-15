# Tiny latency-adaptive direct link

This pass adds an optional two-console UzeLink build while keeping the normal
single-console ROM completely free of link code.

## Size-first protocol

Jump'n Bump gameplay needs only LEFT, RIGHT and JUMP. One complete input sample
therefore fits in a single UART byte:

```
10tttiii
```

- `10`: fixed marker; all legal gameplay bytes are `0x80..0xbf`
- `ttt`: simulation tick modulo 8
- `iii`: LEFT / RIGHT / JUMP

At 60 Hz this is only 60 bytes/sec per console. There are no gameplay ACK,
NACK, ping, checksum, sender, version or wrapper packets. Pass 06 routes those
bytes through the stock Uzebox UART software rings (`UartReadChar()` /
`UartSendChar()`) so the direct cable and future UzeNet transport use the same
kernel serial path.

The history is eight local bytes + eight remote bytes + two one-byte validity
masks. The tick tag is sufficient because the adaptive lead is capped at four
fields, making the modulo-8 interpretation unambiguous.

## Repair without a repair packet

While blocked, local input continues to be captured until the four-field lead
cap is full. At the cap the console repeats its ordinary byte for the blocked
simulation tick. If the peer receives an old duplicate, that duplicate acts as
an implicit request and the peer repeats its stored ordinary byte for the same
tick. No special repair message exists.

## Adaptive latency

Normal direct-link operation settles at one captured field ahead of simulation,
which `JnbLink_LagFields()` reports as zero additional lag. A late peer input
allows capture to continue and automatically grows the cushion up to three
additional 60 Hz fields. After eight consecutive early-ready simulation ticks,
one local capture is held while physics advances normally, paying back one
field. Recovery never runs two physics steps in one video frame.

## Two ROMs instead of role negotiation

To minimize flash, role negotiation is deliberately compile-time:

```
cd default
make link-p1
make link-p2
```

Use `JumpnBump-link-p1.uze` on one console and `JumpnBump-link-p2.uze` on the
other. Both use controller port 1 (`ReadJoypad(0)`). The role only determines
whether the local byte feeds canonical player 0 or player 1. Both machines run the same deterministic four-rabbit simulation. P0 and P1
are the linked humans; P2 and P3 are deterministic bots computed identically on
both consoles, so they consume no extra wire bandwidth.

`make link-pair` builds both variants. The ordinary `make` remains the existing
one-human/three-bot local build.

## Hardware notes

The direct-link build configures USART0 at 9600 baud, then initializes the stock
kernel RX/TX rings. The default link profile is the Catacombs-proven
`UART=2`, 64-byte RX and 16-byte TX configuration. The gameplay layer queues at
most one byte per video field. If the TX ring is temporarily full, the capture
tick is not consumed; it is retried on a later field, preventing silent input
loss.

PD3 is held low only while direct UzeLink owns the physical serial bus, matching
the Catacombs direct-link behavior. A future UzeNet mode will instead enable the
ESP8266 and use the same kernel UART API at its own baud rate. The ring sizes are
Makefile variables (`JNB_UART_RX_BUFFER_SIZE` and `JNB_UART_TX_BUFFER_SIZE`) so
the eventual combined transport build does not require a second UART ABI.

The host regression tests cover both role mappings, all four rabbits in link
play, one-byte framing, delayed input lag growth, stable lag recovery, the
four-field cap, implicit duplicate repair and invalid-byte rejection. Final AVR size and two-console electrical
behavior still need the normal Uzebox toolchain/hardware test.
