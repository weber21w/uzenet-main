# Event-driven Uzenet prototype

Active development copy: `C:/uzenet-master/client-programs/Amoebax`.
The original `C:/uzebox-master/demos/Amoebax` is preserved. Builds use the
kernel/tools in `C:/uzebox-master` and firmware in `C:/uzenet-master/custom-firmware`.
Override `KERNEL_DIR`/`UZEBIN_DIR` for another Uzebox checkout; the AVR test
accepts `UZEBOX_ROOT` for that checkout.

Both variants produce `default/Amoebax.uze`. The normal `NET=0` build
retains single-player and local versus. The `NET=1` prototype's
title offers local VERSUS and UZENET; it omits the CPU opponent to make room
for networking and uses eight rather than sixteen particle slots.

## Running

Use the current UART v4 custom firmware from
`C:/uzenet-master/custom-firmware`, with its saved Wi-Fi and mutual-TLS Room
connection already provisioned as for SFA2. This game does not configure those
settings, flash the ESP, or deploy a server. The module must boot at
**9600 baud, 8N1**. Selecting UZENET escapes the saved transparent connection,
uses `AT+UART_CUR` to temporarily select **57600 baud**, verifies an AT response
at that speed, resumes the connection, then enters binary mode over PA7.
The saved boot rate remains 9600; disconnect resets the module and the AVR UART
returns to 9600. No manual baud change is needed. Amoebax's SPI/audio schedule
has a lower receive-service rate. Its network build also receives during
vertical-sync equalization while preserving the 68-cycle pulse.

Both consoles need this same prototype ROM/rules/assets, PA7 connected to
ESP GPIO0, and PD3 connected to ESP reset as in SFA2. Copy the ROM/dependency
to the SD root as **AMOEBAX.UZE**. The UZE requests 2 MiB SPI RAM. Choose UZENET
on both consoles. Room zero requests automatching, with one local seat per
console. Room supplies the common seed and global seat assignment; the local
seat can be the right-hand well. Either local controller port can supply that
console's input.

Music/background loading completes before both consoles pass a v4 BARRIER.
The countdown then starts. Movement, rotation and soft drop advance the local
well immediately, independently of remote input. The opponent uses confirmed
input only and is displayed behind the owner. Each four-byte input record is
submitted immediately; a second replay tick catches up the delayed display.

`WAIT` above the previews means retained local input filled its bounded queue.
It resumes when delivery progresses. The AVR retains sixteen queued ticks
plus one submitted record; the firmware has its own bounded recovery window. A missing peer/message for about five
seconds, invalid message, or replay checksum mismatch stops the session.
There is no prediction, rollback, speculative garbage or state repair.

B cancels matching. START+SELECT disconnects during the game. Local versus
retains its pause menu. After a verified online result, CONTINUE searches for
another match and QUIT returns to the title. Returning to AT mode resets
the ESP as in SFA2; allow it to reconnect before starting another session.

## Garbage and consistency

Each console is authoritative for its own well. `AX_MatchStepWell` advances
one well without the offline cross-well attack transfer. An owner records
the exact input and newly accepted incoming garbage for each executed tick.

Clears generate attack credit. The other console replays the input and verifies
the generating board before making that credit available. The recipient records
the amount accepted at its next local tick; the sender's replica applies that
same amount at that same tick and rejects amounts exceeding earned credit.
The authenticated ordered input stream delivers each record once, including
after lost network acknowledgments or retried UART commands.

Cancellation uses garbage already accepted into that well's pending queue
when its clear resolves. It never retroactively cancels an attack in response
to a late packet. Consequently this is a receipt-ordered prototype rule,
not a claim of frame-exact offline-versus timing or latency-independent
competitive fairness. Garbage physically falls at the existing safe phase
between pieces, and can be countered while pending. Both consoles agree on
the actual owner decisions rather than predicting simultaneous actions.

The full 32-bit canonical well-state hash is split across consecutive records:
an even tick carries its low half and the next tick carries its high half.
Both inputs send immediately; attack credit waits for the complete hash. Renderer caches,
particles and audio are excluded; cells, resolver state, active pair, RNG,
pending garbage, scoring and input-repeat state are included. Loss publishes
final records; the peer stops its owner and returns verified final records before a
result is shown. Single loss and simultaneous loss have regression coverage.
The session is bounded to 65,535 owner ticks (about 18 minutes at 60 Hz).

## Firmware and memory

The client links the shared `un_minimal_avr.S` v4 implementation. START/POLL,
NAME_GET, BARRIER and INPUT_SEND/INPUT_READ provide setup and input delivery.
No EXCHANGE, CREDIT, REPLAY or CHAT wrapper is used. Streaming requires the
current firmware/emulator with UART operations 32/33 (SERVICE_INFO version 4,
capability bit 7). UART send completion confirms retained firmware storage,
without waiting for a network acknowledgment.
The receive ring has 64 bytes, UART replies are polled (not unsolicited),
and request buffers remain owned through response and final retry encoding.

The matching fingerprint covers rules, prototype protocol code and generated
assets. Wire records carry input/final status, accepted garbage and a hash half.
The transport supplies match identity and ordered frame numbers. Sequence gaps,
invalid records, impossible attack counts and counter overflow stop play.
This is a trusted-peer prototype, not an anti-cheat authority.

## Build and checks

From `default`, run `make NET=1 all` under the existing AVR/WSL toolchain.
`UZENET_FIRMWARE` overrides the sibling custom-firmware checkout path.
`make NET=0 all` restores the normal offline build. No clean is necessary;
the option stamp invalidates objects. Both build variants now use the Amoebax name; the selected variant replaces the default UZE artifact.

From the project root:

```
sh tests/run_netplay_tests.sh
AX_TEST_ELF=Amoebax.elf python3 tests/test_adpcm_vsync.py
python3 tools/check_network_avr.py
```

The first runs paired gameplay with delay, bounded congestion,
garbage accounting, bounded backlog, corrupt-state rejection and result
agreement. It also tests authenticated relay loss/reordering and lost UART replies
with the actual client and ESP endpoint and the load barrier. Startup
tests cover 9600-to-57600 negotiation and missing AT replies at either speed.
The AVR check extends a private copy of SFA2's UART/stack-probe emulator for
AT-mode reception and final-stop-bit TX completion, and runs two actual
ROM instances, real endpoints and authenticated in-process peer delivery.
It verifies the UART dividers during AT startup, compares owner/replica state
after draining, injects a lost reply, checks
hardware RX overruns and measures stack use. Its report is
`default/network-test/results.json`.

The report records owner ticks, final-state agreement, UART overruns and observed
stack headroom. These checks measure exercised paths, not every stack path.
`tools/check_puzzle_input_stream_local.py` in the server root additionally runs
paired cartridges against an isolated real Room TLS/UDP server. Both clients
advance 119-120 updates in 120 video fields and keep advancing while the peer is
paused. Two received records fit in the existing receive buffer, allowing
input transmission to continue while one remote record awaits replay.
The UART endpoint test advances the clock during reply reception to check that
a fresh reply cannot be mistaken for a peer timeout.
The ROM target depends on the HEX output so direct and parallel builds package
the current program with its appended SD data. Physical UART,
Wi-Fi, public matchmaking and Internet latency still require hardware testing.

## Player names and result menu

The network build is branded Amoebax and loads its SD data from AMOEBAX.UZE.
AMOENET1 remains the internal room identifier. Build with NET=1 for Uzenet;
NET=0 produces the offline variant under the same output filename.

Player names are fetched through UART v4 NAME_GET before loading the wells.
Each name is centered beneath its global seat's well, uppercased and limited
to 12 tiles. Missing names fall back to PLAYER 1 / PLAYER 2 after a bounded
wait. Names are drawn once per match; particles restore the underlying tiles.

After a match, release the controls, then choose CONTINUE or QUIT with Up/Down
and confirm with A or Start. B does not quit. A direction and confirm pressed
together only moves the cursor. CONTINUE starts another local round or searches
for another Uzenet match; it does not promise a rematch with the same opponent.
