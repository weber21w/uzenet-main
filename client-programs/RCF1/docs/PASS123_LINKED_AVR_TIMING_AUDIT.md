# Pass 123 — linked AVR timing audit and exact 1820-cycle scanline

Pass123 adds a **final AVR link gate** on top of pass122's per-object assembly
checks.  The audit links the custom ADPCM4 mixer, SPI-VRAM renderer and kernel
glue into one `elf32-avr` image using audit-only external-symbol stubs.  This
resolves internal CALL/RCALL/RJMP relocations and makes code layout testable.

## Defects found only after final linking

### 1. Fine-X entry stubs were not actually assembled

Pass122 wrote entry macros on one line:

```
label: nop; movw ...; rjmp ...
```

Both AVR GAS syntax and the LLVM AVR assembler treat semicolon as a comment
leader in this context.  The linked symbol layout showed each eight-entry block
was only 16 bytes: only eight NOPs existed.  The MOVW/RJMP text had been
comments.

Pass123 emits every instruction on its own line.  The final link now verifies
that each fine source-combination block is exactly:

```
8 entries * 3 program words * 2 bytes = 48 bytes
```

This is a mandatory release assertion.

### 2. Fine X began two cycles later than aligned X

Pass122's precomputed fine target pointed at a 32-entry RJMP table, while the
aligned target pointed directly at its source-entry stub.  Fine-X lines were
therefore shifted right by one RJMP = two CPU cycles.

Pass123 removes the table.  `RcProAmVmFinalizeHotTargets()` now stores the
program-word address of the final entry stub directly.  Each block has a
three-word stride, so foreground setup computes:

```
target = source_combination_base + fine_x * 3
```

All aligned and fine-X paths now have the same four-cycle target stub before
the first pixel sequence.

### 3. Per-line sync_pulse accounting did not fit

The visible loop generated HSync directly but still performed:

```
LDS sync_pulse
DEC
STS sync_pulse
```

on every line.  That costs five cycles.  Stock scrolling Mode 3 does not pay
that cost for manually generated visible HSyncs; it subtracts the full visible
line count from `sync_pulse` once after the raster.

Pass123 adopts the same scheme.  The hot loop contains no per-line
`sync_pulse` load/store.  After 224 visible lines it performs one bulk
subtraction by `RCPROAM_VM_VISIBLE_LINES`.

## Exact steady-state line model

The current linked contract is:

```
CBI start -> SBI start (unchanged mixer edge)       136
SBI instruction                                       2
post-edge ADPCM4 + SPI-VRAM mixer                    209
RCALL renderer + hot dispatch + direct entry stub     17
240 visible pixels * 6 cycles                       1440
renderer epilogue (CS high, black, RET)                9
SRAM line counter + taken BRNE                         7
                                                    ----
                                                    1820 cycles
```

At 28.63636 MHz, 1820 cycles is one NTSC scanline.  The model places the first
visible pixel 228 cycles after the SBI instruction starts, or 226 cycles after
the physical rising edge if that edge is taken at SBI completion.

The right-side budget is exactly 16 cycles after the 240 six-cycle pixel slots:
nine cycles of renderer epilogue plus seven cycles of line-counter bookkeeping.
There is intentionally no extra per-line padding.

## First-line phase

`rcproam_vm_prime_frame_start()` is now cycle-balanced between `fine_y==0` and
`fine_y!=0`; vertical fine scroll can no longer change the first HSync phase.
The absolute first-line alignment still remains exposed as
`RCPROAM_VM_FIRST_LINE_PAD` and is left at zero until this mode is linked into
the user's complete Uzebox kernel and checked against the kernel's actual
video-mode entry phase/hardware raster position.

This remaining trim affects only the first falling-edge placement.  The
steady-state line-to-line period is now explicitly modeled and gated at 1820
cycles.

## Final-link audit

`audit_avr_link.py`:

- assembles all timing-critical sources as ATmega644 objects;
- links them into one final AVR ELF using `audit_avr/link_stubs.s` and
  `audit_avr/linker.ld`;
- rejects unresolved symbols;
- verifies the fine-entry block geometry in the linked symbol table;
- verifies real fine-entry machine bytes/disassembly;
- verifies the audit image stays inside 64 KiB flash / 4 KiB SRAM;
- verifies the 1820-cycle steady-state equation.

The audit-only `.text`/`.bss` sizes are **not** a production game-size report;
the stubs replace the rest of MegaBomber/Uzebox and exist only to exercise
relocation and timing layout.
