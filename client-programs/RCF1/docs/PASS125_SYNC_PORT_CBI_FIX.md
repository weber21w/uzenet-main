# Pass 125 - SYNC_PORT CBI I/O-address fix

The traditional `default/` build exposed a real avr-gcc assembler error in
`videoModeRcProAmSpiVramKernelGlue.s`:

```
Error: operand out of range: 37
```

Both manual HSync falling-edge instructions used:

```
cbi SYNC_PORT,SYNC_PIN
```

On the stock Uzebox kernel `SYNC_PORT` expands to the AVR register symbol
itself (PORTB in this configuration).  That symbol carries its data-memory
address (37 decimal), while CBI/SBI encode the 0..31 I/O-space address.

Both sites now match the stock Uzebox idiom:

```
cbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
```

No instruction count or timing changes.  The pass123 linked timing contract
therefore remains 1820 cycles per steady-state scanline.

Validation after the fix:
- traditional build-layout checks: PASS
- real ATmega644 AVR assembly: PASS (3 critical objects)
- AVR disassembly sanity: PASS
- final linked AVR audit: PASS
- steady scanline contract: 1820 cycles
