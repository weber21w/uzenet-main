# Faster sprite edges and decimal formatting

Default builds simplify transparent sprite-pair composition and replace
general word division by ten with an exact AVR multiply routine. Gameplay,
actor limits, projectile priority, raster timing and miss accounting are
unchanged. TAS builds retain their previous instruction bytes.

## Assembly changes

`ComposeHeroRow` already skips zero pairs and handles two opaque pixels
separately. Its remaining background path therefore has exactly one opaque
pixel. The default path selects that pixel directly, avoiding the repeated
masks and tests for the other pixel. Hurt flashes still support black.
This saves six flash bytes without extra registers or stack use.

`DivideByTen` computes `floor(n * 0xcccd / 2^19)` for every unsigned
16-bit input. It retains all middle-product carries, then calculates the
remainder from the original low byte and ten times the quotient. Its
28 instructions occupy 56 bytes and take 36 cycles including RET, before
caller/interrupt overhead. It returns the same quotient/remainder register
pairs as libgcc, preserving the decimal loop's count, bias and destination.
Decimal, DecimalAscii and the rotating projectile start use this routine.

The HUD previously held treasure in r0/r19 while formatting other numbers.
Those registers now belong to the multiplier, so default HudInventoryText
temporarily pushes the two treasure bytes and pops them before formatting
treasure. This dependency was caught by completed-image comparison and
corrected before the final benchmark. The HUD also formats consumable units
directly and initializes their already-blank padding cells up front,
eliminating two discarded digit calculations. Displayed values are unchanged.

## Short level 9 result

Two players walking and shooting for 120 updates, compared to the preceding
deadline-handoff build:

| Measurement | Before | After |
| --- | ---: | ---: |
| Average elapsed cycles per update | 117,655.92 | 117,183.56 |
| Maximum elapsed cycles | 504,865 | 504,549 |
| Total misses | 8 | 8 |
| Displayed partial frames | 8 | 8 |
| Fallback black frames | 0 | 0 |

The average improves by 472.36 elapsed cycles (0.40%). All handoffs still
count as misses; this pass does not reduce their number. The goal remains
zero misses. These elapsed measurements include interrupts and display waits.

Sixteen production drawing fixtures save 2,378..2,738 elapsed cycles per
draw, averaging 2,574.75. They force number redraws more often than normal
gameplay, so this is not the average saving on every game update. Completed
sprite pixels, HUD pixels and packed cell descriptors match. The isolated
untouched stack guard is 135 bytes before and 137 afterward, not a measured
whole-game stack bound.

## Verification and footprint

- All 65,536 divider inputs produce exact quotient/remainder results and
  preserve r18/r20/Z and zero r1.
- Existing decimal tests pass 655,360 numeric/ASCII formatting cases,
  including all word values, widths one through five, truncation and guards.
- HUD tests cover all health/treasure words and all consumable byte pairs
  across 65,536 cases, including rank notices and scratch guards.
- The codec/row test passes 256 encoder inputs and 16,384 guarded composed
  rows, including all fine X offsets, clipping, hurt colors and transparency.
- All 52 gameplay fields plus actor/NES/projectile hashes match over the
  120-update benchmark; three full 128 KiB SPI snapshots also match.
- Protected TAS input sections are byte-identical: ComposeHeroRow 196,
  HudInventoryText 138, DrawShots 214 and Decimal 28 bytes. No full TAS
  replay was needed for these equivalent assembly changes.
- All 114 embedded assets, PAUSE.DAT and the firmware CRC verify.

Flash is **61,388 / 61,440 bytes**, leaving **52 free**, a net increase of
36 bytes for the speed improvement. Static SRAM remains **3,883 bytes**,
with a **213-byte stack reserve**. No executable copies were created; all
emulator runs reused default/cuzebox.exe. This build is local; uzenet.us
is unchanged.

Reports and prior source/firmware are under `build/compose-nibbles/`.
The final gameplay trace is `build/monster-animation/compose-nibbles-final/`.
The earlier `compose-nibbles-after` trace is an intermediate build, superseded
by the corrected final HUD formatter.

UZE SHA-256:
`afaac9ada4d1d97c1ac83fae4d176e7d08431e40a24f1060247fd7941ef4b4b6`.
