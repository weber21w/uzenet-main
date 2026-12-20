# Pass 127 - traditional AVR size report

The normal `default/` build now always invokes:

```
avr-size -C --mcu=atmega644 RcProAm.elf
```

This restores the standard Uzebox end-of-build report with `Program:` and
`Data:` byte counts and percentages on Linux/WSL as well as Windows.

The previous Makefile selected `avr-size -A` on non-MINGW hosts, which printed
raw section sizes instead of the familiar AVR memory-usage summary.

No renderer, mixer, SPI, or timing code changed in this pass.
