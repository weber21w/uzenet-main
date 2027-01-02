# Jump'n Bump native arena stream, JB/2

Build 76 selects `JNBBOT01`, compatibility 76, configuration `J B 2 0`, one
controller, four seats and width flag 33. All cartridges upload their own input
and display the latest server states immediately. The native server is outside
all four player seats. Every empty seat is a server bot; local AVR play retains
its original bot implementation.

Room emits authenticated `0x90` server-state datagrams: width byte 65, 16 payload
bytes, 56 total bytes. Payload: admission epoch LE16, one existing lossless
11-byte rabbit record, KPH LE16, and the high byte of kills (clipped to 65,535).
The low kill byte occupies the original rabbit score field. KPH is calculated
from a wide server kill counter and the current occupant's monotonic join time;
new occupants reset score/time without changing rabbit motion. Four records are emitted per
60 Hz tick. Outer sequence authenticates/replay-fences packets; the 32-bit frame
fences per-rabbit reorder. Membership epoch changes invalidate old inputs and
states without resetting the native world. Former occupants' keys are revoked.

The portable endpoint presents the same UART `0xb2` stream used below and sends
controls only for its leased seat as authenticated relay input. It accepts world
state only through the server authentication domain, never from another player.
Python and native browser gateways allow this new inbound shape only for the
exact arena configuration and refuse to sign outgoing server-state records.
There is no interpolation or prediction.

The endpoint keeps KPH/kill-high bytes in snapshot banks 8..11 and emits world
records first. About once per second (and after a membership change), it emits
a stats UART body of length 17: `b2 epochLE16 fe rabbitSlot text[12]`. Text is
ASCII `025 KPH00180`, or `999+KPH65535` for score overflow. Stale epochs are
ignored. While the room is up the endpoint also repeats its roster record every
second, and it reports a lost room with a four-byte error. Five seconds without
any valid frame therefore mean that the module itself has gone, and the cartridge
leaves the match with error 1. The cartridge stores four texts in bank-zero SPI RAM D0C4..D0F3 and
renders six paired glyphs beside each existing icon; no permanent SRAM is added.
Stats text uses authenticated server state and the endpoint does the division,
formatting and low-rate scheduling. UART world and roster bodies stay unchanged.

See `../../../uzenet-jnb-arena/README.md` for build/deployment instructions.
The JB/1 material below documents the retained legacy player-hosted protocol;
its host authority and admission barrier do not describe build 76 arenas.

## Historical JB/1 protocol

# Jump'n Bump snapshot stream, JB/1

The UART-v4 START configuration uses identity `JNBBOT01`, compatibility 1,
profile 8, width flag 33, and configuration bytes 12..15 `J B 1 0`.
These match options separate this codec from older CHAT-only rooms.
No Room server change is required. Both the cartridge and its ESP/browser
endpoint must include this implementation.

The host simulates all four rabbits once per video field. Other consoles
upload their own compact controls once per field. Steady traffic uses
opcode 38 to enable the existing full-duplex `0x31`/`0xb2` snapshot stream.
Two eleven-byte records fit each UART batch. This traffic has no reliable
message ACK, retransmission queue or interpolation delay. Loss replaces a
state with the next newer state; host authority and admission barriers remain.
The JNB peer send interval is one millisecond, allowing both state packets
to leave during a browser emulation burst. The existing global packet limiter remains in force.

## Compact record

`jnb_stream.h` is the encoding reference. Byte positions are zero-based.

| Byte | World state from host |
| --- | --- |
| 0 | Rabbit 0..3 |
| 1 | Whole X, low eight bits |
| 2 | Whole X, high two bits; biased whole Y, low six bits |
| 3 | Biased whole Y, high four bits |
| 4 | X fraction, six bits; Y fraction, low two bits |
| 5 | Y fraction, high four bits; spring phase, high nibble |
| 6 | Packed animation/frame |
| 7 | State flags |
| 8 | Score |
| 9 | Animation tick |
| 10 | Host tick modulo 256 |

Positions preserve the original signed Q10.6 representation. Whole Y is biased
by 512. Valid X is 0..21567; Y may be negative and is bounded above by 17408.
The surrounding UART/UDP envelope supplies the admission epoch and per-rabbit
network sequence. A client input record uses byte 0 for its own seat and byte
7 for left/right/jump bits 0/1/2; other bytes are zero.

Endpoint slots 0..3 hold host world state. Slots 4..7 hold client inputs.
Clients accept world state only from host seat 1; the host accepts a client's
input only for that client's own active seat. This avoids sharing a world
state slot with incoming input for the same rabbit. RCF1 retains its original
codec, ownership and slot handling.

## Roster event

JB/1 additionally recognizes a thirteen-byte `0xb2` payload:
`[epoch_le16, 255, active, pending, phase, ready, six_zero_bytes]`.
It is sent on change and once per second while streaming is enabled, including
admission phases. The sentinel is outside the valid rabbit range. This removes
steady tagged LOBBY polls. Admission and the initial full-world transfer still
use the reliable lobby/CHAT paths, followed by fresh stream enablement.

## Validation

`sh tests/run_jnb_stream_endpoint.sh` runs the existing RCF1 regressions,
258,816 codec round trips, two/four-player 60 Hz streams, duplicate/loss tests,
and ownership checks against the production portable endpoint and relay code.
`tools/check_stream_rate.js` separately measures the actual AVR game with two
private candidate browser endpoints and the real Room. It writes rates and
the tested cartridge SHA to `tests/build/stream-rate.json`.

The ROM uses 64-byte UART rings and cycle-balanced HSync receive backpressure.
Display-list constants live in flash; sprite capacity and audio sample rate
are retained. Physical ESP/Uzebox behavior still needs validation.

## Online entry (build 74)

Selecting UZENET is the start intent. The first console requests LOBBY action 1
as soon as it owns seat 1; other consoles only poll until the host starts.
All four rabbits remain active and unowned seats are host-controlled bots.
Late admission retains the existing finish/setup/ready barrier and live world
transfer. No protocol/configuration bytes or stream codec changed.
