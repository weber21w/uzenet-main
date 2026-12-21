# Pass 36 - unified Pair14 link core

Pass 36 preserves the Pass 35 resident 608x200 renderer, 469-solo dependency,
60-lemming simulation, torus/gadget support, and physics hot-path caches. The
change is isolated to deterministic two-player scheduling and transport.

## One deterministic core

`LinkCore` owns the tick-tagged local/remote histories and the adaptive field
scheduler. Direct UART and UzeNet feed the same decoder and consume the same
`LinkFrame` API. The game no longer has separate cable and online gameplay
queues. Local camera/pointer/HUD state never enters LinkCore.

## Pair14 gameplay word

There are 844 command values per tick:

- 0: NONE
- 1: QUIT
- 2: RATE-
- 3: RATE+
- 4..843: `4 + lemming*14 + skill`

The semantic value is:

```text
semantic = (tick_mod_16 * 844) + command
raw14    = semantic + 128
byte0    = 0x80 | (raw14 >> 7)
byte1    = raw14 & 0x7f
```

Valid gameplay raw values are 128..13631. This makes byte 0 `0x81..0xEA` and
byte 1 `0x00..0x7F`. At 15 Hz this is 30 bytes/sec/player. No gameplay ACK,
NACK, ping, version, sender, CRC, or wrapper command is transmitted.

The 8-entry history plus modulo-16 tick tag gives a bounded, unambiguous future
window. Direct cable retries only the existing two-byte word when blocked; an
old duplicate implicitly requests the corresponding stored local word. UzeNet
uses ordered/reliable Room transport and never runs the cable retry path.

## Adaptive field lag

Input capture runs every four 60 Hz fields regardless of whether simulation is
blocked. Simulation is a separate clock. If the peer word is late, the current
physics tick waits one or more fields while fresh local input continues to be
captured/transmitted. `lagFields` therefore represents an automatically built
jitter cushion rather than a negotiated setting.

A tick that executes after field four adds its excess fields to the cushion. If
a connection is stable and both words are already present at field three for
eight consecutive ticks, the next eligible tick executes at field three and
removes one lag field. Two physics ticks are never executed in one video frame.
The maximum cushion is 28 fields; the 8-tick history bounds unrecoverable delay.

## UzeNet setup

The AVR still identifies `UZELEM00` and uses the existing Room RSVP/join/ready
setup commands. Pair14 mode is selected by Room from its trusted ROM identity;
there is no wire negotiation. UzeNet gameplay is the exact same two bytes as
direct UART, relayed unchanged by Room. Reserved Pair14 raw values 13632..13639
carry the small setup replies needed by MegaLemmings (RSVP, slot, match, peer-ready,
left/error), also as exactly two bytes.

## Memory

The deterministic history reserves 64 bytes in SPI RAM Bank 1 immediately after
the 2,600-byte resident song cache. The currently used layout is 48 bytes:
16 local-word bytes, 16 remote-word bytes, 8 local tags, and 8 remote tags. No
new persistent AVR history arrays are allocated.

## Validation

The host suite exhaustively round-trips all 16 tick phases x all 60 x 14 skill
assignments plus NONE/QUIT/RATE commands, exercises cable tick gating, implicit
retry, adaptive lag growth/recovery, and UzeNet semantic parity through the
same core. Existing resident-world, torus, gadget, 60-lemming, physics-cache,
music, and video timing regressions remain in the suite.
