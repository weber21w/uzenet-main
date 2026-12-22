# Local build 135: score-digit formatting in assembly

`tools/native_hud_score_digits_avr.S` replaces UpdateScoreDisplay and the static
UpdateSingleScoreDisplay helper. Their original C bodies remain noncompiled in
`docs/reference/hud_score_digits.c.txt`. Score digits and life icons now both
use standalone assembly formatting and the existing nibble HUD writer.

The formatter emits leading blanks until the first nonzero nibble, then emits
all remaining digits and a fixed terminator. The two seats keep offsets 0/13
and digit bases/terminators 1/12. Each low nibble is reloaded after its high
nibble's callback; a leading blank likewise precedes a fresh low-nibble read.
PlayerCount is read after player zero's terminator callback, so a callback may
still enable or disable the second score. Callee-saved state survives callbacks,
r1 remains zero, and no persistent scratch or interrupt masking is added.

All 466944 comparisons pass: 8192 mixed leading-zero/callback cases, all 65536
values for each of the three byte-pair positions in each player's score, and
65536 PlayerCount/score-pattern combinations. The writer mock records up to 14
glyph snapshots, mutates score bytes, PlayerCount and Temp5E, and clobbers caller
registers. The entire 1037-byte game RAM image, guards, callback trace and zero
register are compared against retained C. Raw score bytes include noncanonical
BCD nibbles; this checks the formatter's character stream without changing the
packed writer's documented 0..22 canonical-glyph input domain.

Every timing batch improves its maximum. The worst fixture call is 3686 cycles
versus 3770 for C; aggregate fixture cost is 835297997 versus 863793189 cycles.
These costs use an instrumented writer and direct test-side RAM access, not the
old production reader path or a whole frame. Production score reads now use the
generated direct RAM offsets instead of the C formatter's checked dynamic reads.

The new formatter is 112 bytes, replacing 160 bytes of linked C. Removing those
C call sites also lets LTO specialize the remaining packed-RAM reader from 96 to
64 bytes. Total program size drops 80 bytes to 61052, leaving 388 before the
audio boundary. SRAM remains 2000 fixed bytes, 60 tiles and a 176-byte stack
reserve. The game-state layout and 1040-byte Room payload are unchanged.
Compatibility ID advances to 135; displayed version remains v1 development.
Old/new formatter disassemblies and the original C source are archived.

96 deterministic fixtures match every one of the 1037 physical game-state bytes
and carry over 384 actual AVR Frame updates against build 134. Portable parity
also passes 19200 frames. All 9220 video fields pass, including independent
source-pixel checks for every slot 0..59 on both audio backends. The measured
suite maxima fall from 79082/100949 preparation/composition cycles to
75003/97936; these are suite observations, separate from the isolated formatter
measurements above. Sync, cadence, retained-image and overrun checks pass.
Peak stack remains 150, leaving 26 untouched. Every runtime ROM test explicitly
enforces a 16-byte guard within the full 176-byte reserve.

Attract, offline builds, SPI-loaded audio and synth fallback pass. Both explicit
no-SPI boot configurations pass audio-scope checks for all 19 effects.
Paired play matches 138 states through 178 steps per seat, covering late join,
prediction, names, both-seat reentry and BACK/QUIT.
Physical hardware remains untested. The ROM is still 187904 bytes; appended
audio and all four score sectors match build 134. Shared firmware, shared kernel,
private kernel source and the shared emulator executable are unchanged.

CUEX remote HEAD is still 70a80ad5dff491d4dab2b171fa5c2160883f5085. Verification
uses the clean isolated OpenSSL/Timer1/GPIO build, binary SHA
68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727.
The native-layout life formatter also passes 139264 comparisons again.
The two unit checkers now select the packed AVR map explicitly and compile-time
check its 1037-byte size. Earlier unit runs selected the unpacked map: the
formatter operands had identical offsets, but their canary allocation was larger.
The reported results here use the explicit native map; historical archives are
preserved. The finalizer checks the 1039-byte guarded storage in every one of
the 57 score-fixture ELFs. The tool wrapper later reported status 143; an
independent dump audit verifies success markers, zero errors, zero r1 and complete
case counters in every fixture. That machine-result audit is archived. Build-133 compact/flag reports remain baseline evidence. Live TLS remains build-128 historical evidence; score submission is
still unverified because the emulator lacks its score-service adapter.
Production C conversion continues. Nothing was published; public build stays 106.

Results are in `default/native/iteration265-verification.json`; every file in
`default/native/iteration265-build135/` is hashed, including source snapshots,
ROM/ELF/HEX/map, comparison reports, disassemblies and logs.
