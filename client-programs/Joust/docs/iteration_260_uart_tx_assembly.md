# Local build 130: UART transmit adapter in assembly

`tools/native_uart_tx_avr.S` replaces the compiled-C um_write adapter and its
inlined private-kernel UartSendChar implementation. The game now supplies the
nonblocking UART-v4 producer directly in assembly. The private kernel source
was not edited; its generic C sender is no longer referenced by this adapter
and has no linked implementation in the final ELF. Retained behavioral C is in
`docs/reference/uart_tx_adapter.c.txt`, checked against the build-129 adapter and
unchanged private-kernel sender by the finalizer.

The adapter computes next=(head+1)&3 and returns zero when that index equals the
tail. Otherwise it stores the byte using a second volatile head read, publishes
the new head, and returns one. Both head reads and the tail read are retained
in their original order. Publishing after the byte store keeps the consuming
UART ISR from observing an unwritten entry. There is no interrupt masking,
local stack or callee-saved scratch. r1 stays zero; the byte return is canonical.
The four-byte ring assumption is checked by the assembler and the C ABI check.

The old C boolean path normalized UartSendChar's signed zero/-1 result. Assembly
returns the final zero/one directly. The linked adapter shrinks from 46 to 40
bytes, and its fixture maximum falls from 35 to 32 cycles, including the shared
invocation wrapper. Total fixture cost falls from 9,455,424 to 8,642,304 cycles.
Every batch has a lower maximum. These costs describe the adapter fixture,
not a whole frame or a claim that UART byte timing changed.

The fixture passes 270,336 comparisons: 8,192 mixed-buffer cases plus all four
valid head indices crossed with all 256 tail bytes and all 256 input bytes.
Invalid head indices are deliberately excluded because the retained C would
index beyond the four-byte array. It checks full and available states, exact
buffer contents, head/tail values, guards, return values and r1 against both
an independent queue expectation and retained C. A global game-RAM-sized canary
is checked after every batch. The comparison C body remains 46 linked bytes.
The finalizer additionally checks the production machine instructions for both
head reads, the tail read, data-before-head stores, direct returns and the
absence of stack or interrupt-mask instructions. Both old and new disassemblies
are archived. Snapshot comparisons alone do not establish intermediate store
ordering; that ordering is established by this instruction audit.

The final program is 61,200 bytes, six fewer than build 129, leaving 240 before
the audio boundary. Fixed SRAM stays 2,128 bytes, with 56 RAM tiles and a
176-byte stack reserve. The pump remains 1,278 bytes; Complete 250; LocalBegin 42.
The workspace aliases share the unchanged 46-byte borrower. Appended audio and
all four SD score sectors match build 129 exactly. Compatibility ID is 130;
displayed version remains v1 development.

CUEX remote HEAD remains `70a80ad5dff491d4dab2b171fa5c2160883f5085`. Verification
uses the clean isolated OpenSSL, Timer1 and GPIO build at
`/home/datastream/.local/share/joust-dev/cuex-70a80ad5-ssl`, binary SHA
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
The shared executable, shared firmware and shared kernel were not modified.
Runtime ROM tests explicitly enforce a 16-byte guard with all 176 bytes reserved.

All 9,220 video fields pass, including independent source-pixel checks of every
RAM tile slot for both audio backends. Worst preparation remains 79,075 cycles
and composition 100,951. Attract, SPI loading, synthesized fallback, 19 synth
effects and the offline build pass. Peak stack remains 150 bytes, leaving 26
untouched. Physical hardware was not tested.

Paired play matches 138 shared states through 178 steps per seat. Late join
preserves host progress; both-seat reentry, prediction, mapped names and BACK/QUIT
pass. UART checks report zero errors and maximum line deviation of two.

The build-128 live identity and automatic TLS profile remain available outside
the repository; their sanitized results are retained as historical evidence.
No live certificate setup or production score/room test was repeated here.
Score submission remains unverified because CUEX still lacks its score-service
adapter override. Online-leaderboard UI remains disabled. Nothing was published;
the public build remains 106.

Final results are `default/native/iteration260-verification.json`; the archive
`default/native/iteration260-build130/` retains ROM/ELF/HEX/map, sources,
comparison/timing/pixel checks, logs and hashes covering every archived file.
Credentials are excluded. Production C remains in Start/Stop, the pump's
transport/dispatch and score scheduling, ROW replies, private startup/SD/audio/
kernel utilities and asset/state declarations. Inspect guards and linked symbols
before choosing the next bounded conversion.
