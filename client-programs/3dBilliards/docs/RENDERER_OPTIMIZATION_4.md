# Build 5 optimization and validation

Build 5 collects the three earlier optimization passes and unrolls packed-row
fills into groups of four stores in both scanline directions. Short runs and
odd nibble endpoints retain their exact handling. The AVR routine touches
only call-clobbered registers, leaves r1 unchanged and never masks interrupts.
The kernel, input, physics results and power-r1 wire protocol remain shared.

Compared with the previous arithmetic preview, average decoder cycles per row
fall from 635.50 to 478.05 (24.8% less). Manual-camera completed frames increase
from 17.6 to 18.3 per second. Actual committed camera changes remain 9.9/s,
with no skipped yaw steps. These counters measure completed framebuffer
publications; repeated pictures can occur. Title completed frames remain
18.933/s, and the whole-break sample remains 18.817/s. All nine one-second
break windows advance physics at 22 Hz. The first four busy break seconds
average 22.25 completed frames/s.

Compared with published build 4, the accumulated changes improve manual-camera
completed frames from 13.9 to 18.3/s and busy-break frames from 17.25 to 22.25/s.
Earlier passes cache expanded shot backgrounds in SPI RAM, tighten dirty
bounds, decode mirrored rows directly and accelerate exact fixed-point
products. All arithmetic preserves negative rounding and state records.

Program use is 60,398 bytes (670 fewer than build 4), with 3,248 static SRAM
bytes. The single padded cartridge is 61,992 bytes including its 40-byte
appended dependency. Its title spelling now matches the canonical client.
Final SHA-256:
`7e69460d99e92dfc3b236a756505becbeb1d7bd3529c930fa06c4a4357cc3e22`.

The performance sample predates the title spelling correction: its AVR program
and appended payload are byte-identical to the final image; only header bytes
23-24 differ. Native final-candidate receipts use the final hash above.

These are AVR-emulator measurements. Private verified TLS match testing does
not establish physical-console or public-WAN qualification.

Final-image validation passed all 64 actual AVR framebuffer comparisons,
manual wrap and shot-camera freeze, static/main-stack guards, the complete
title rack and clean starts, both mouse ports and simultaneous joypad input.
A complete six-shot mixed match against published Uze8Ball build 8 passed over
verified private TLS, with all Ball and Match bytes identical after every
shot, the called eight and final winner. Host physics, gameplay, art, memory,
kernel and packaging regressions passed. Existing exact-arithmetic evidence
covers 33,537 cases against the unchanged pinned multiplication assembly.
