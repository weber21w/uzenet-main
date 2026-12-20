# Iteration 47: online two-player 8-ball

The `uzenet` and `uzenet-safe` profiles use the current custom Uzenet UART v4
firmware configured by UNTool. Older ESP-AT-only clients are not supported.
Saved Wi-Fi/TLS credentials and server configuration remain the dongle's job.

`pool_net.c` runs a nonblocking connection, matchmaking, input, checksum, and
cancellation state machine. PA7 entry uses the shared v4 client. The stock
kernel UART=3 uses a 128-byte RX ring and a 16-byte TX ring at 115200 baud.
There is one outstanding request, with the original request buffer retained
until both TX and the matching response have completed. A lost reply retries
the same tag after 250 ms. A completed WAIT uses a new tag. CRC failures and
stale replies cannot grant a simulation tick. UART faults and invalid grants
stop the game. Live input/checksum waits expire after 15 seconds; matchmaking
can wait for another player until cancelled.

START advertises `UZE8BALL`, a generated source/profile fingerprint salted with
the selected race, a zero public-room key, one local seat, two total seats, redundant transport, deferred
replies, two pad bytes, zero input delay, and zero rollback. Both consoles
must use the identical built ROM and race setting. The server assigns P1/P2;
the fixed rack and first breaker are deterministic. Only the active seat's
pad controls the table, with a separate previous-pad value for each seat.
The entire game state machine, including cue animation, pocket timers, pauses,
break choices, scores, and rack transitions, advances only on input grants.
Every 64 granted ticks, both peers submit an FNV-1a hash of ball/rule/match
state. Rendering and audio progress independently during transport waits.

Cancellation finishes an in-flight serializer before borrowing its buffer for
CANCEL. An acknowledged cancellation can reuse the UART session; a timeout or
damaged session resets the dongle with PD3 before a fresh handshake. B+Select
provides a local exit even when no further peer input can arrive.

The network sprite banks remove redundant sub-tile position variants while
retaining all rotation appearances. This saves 8,544 ROM bytes and retains
one RAM tile per full-size ball. Background/static rack art is unchanged.
HUD literals use program memory. Game C code uses LTO, shared prologues and
bounded inlining; the kernel and shared-page background table remain ordinary
objects. The shared Mode 13 table must still link at flash 0x0100.
The audio bank contains exact copies of stock triangle/square waves 2/3/4,
remapped to slots 0/1/2. Omitting unused waves saves another 1,792 ROM bytes
without changing the sound effects. `verify_pool_waves.py` checks every sample.

The packaging script checks the complete HEX address range before packrom,
then verifies the padded `.uze` header, exact dependency length, and embedded
payload. All assets are compiled into flash; the appended 40-byte payload is
a build manifest. Only the `.uze` is needed on the SD card.

The host network fixture exercises GPIO entry, fragmented/corrupt/stale frames,
immutable retries, input ownership and button edges, simulation freeze during
missing grants, checksums, UART faults, reset fallback and acknowledged CANCEL.
Run it with `sh tools/run_uzenet_tests.sh`. The original host suite covers local
gameplay, CPU, rendering, audio and art regeneration. Physical video/UART,
stack usage under interrupts, and WAN latency require hardware testing.

The optional `tools/test_uzenet_pair.py` drives two real AVR emulations against
private local Room and Identity services. It checks matchmaking, a break shot,
two periodic state checks, pause/resume, exit, and rejoin, and saves screenshots
and a JSON receipt. Pass `--emulator /path/to/cuzebox` and
`--server-root /path/to/uzenet-master`. Use a TLS-enabled emulator with the
current CANCEL extension; older snapshots may lack it.

The completed AVR-GCC 5.4 network build measures 56,608 bytes of program space
and 3,410 bytes of static SRAM, leaving a 686-byte stack/headroom ceiling.
The padded cartridge is 61,992 bytes including its 40-byte embedded manifest.
The local balanced profile also fits the bootloader limit (61,068 bytes).
Both host suites and the paired AVR integration test pass. The paired receipt
is [saved here](validation/iteration47_uzenet_pair.json), with an
[actual Mode 13 screenshot](previews/uzenet_actual_mode13.png).
