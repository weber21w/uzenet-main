# Private kernel: eight-bit controllers, local build 64

The game already contained an independent kernel directory. Files were verified
to be ordinary private files, including a hard-link check, before specializing
that copy. No replacement from the shared tree was needed. The shared kernel
and shared firmware are not edited. The native builder now includes forked
input sources in source provenance as well as compiling the game-local reader.

## Input implementation

kernel/joustControllers8.s samples both controllers in one eight-clock loop,
retaining the stock minimum latch/clock delays. The path uses only caller-
clobbered registers, reads active-low data for both ports together, and leaves
the clock high. The original exact four-button reset chord remains. Eight
clocks cannot supply the old post-16-bit connection probe, so its unused status
is zero. SNES mouse support is explicitly rejected by this reader.

The private kernel removes the stock C ReadButtons/ReadControllers definitions.
Two one-byte low states replace the previous two pairs of 16-bit low/high
states, freeing six bytes. ReadJoypad still returns a 16-bit result, explicitly
clearing the high return byte. Unused controller-extension state is no longer
allocated or initialized.

The private default JOYSTICK layout is NES: first button is logical A
(confirm/flap), second is logical B (BACK, and flap in gameplay). These are
B and Y on a SNES pad. Physical SNES A/X/L/R are later serial bits and ignored.
Directions, Start and Select are unchanged. JoustMapController8 swaps the nibbles and swaps the two console-switch bits to
produce the existing up/down/left/right/A/B/Start/Select game byte. Its high
return byte is zero. The network input format and core gameplay are unchanged.

## Checks

Actual GPIO tests exercise 150 valid/tail-bit patterns on both ports, checking
every received low byte, two latch edges and sixteen clock edges (eight pulses)
per poll. Opposite d-pad pairs are excluded because the emulator normalizes them
before serialization. Seven upper-bit cases verify the tail is ignored. The
four-button chord reaches SoftReset. The old build's same measurement produces
32 clock edges and 679 cycles. The new path takes exactly 338 cycles throughout
the tested calls, 50.2% fewer. The comparison covers controller calls, not the
whole VSYNC handler or game frame.

A separate actual-AVR fixture exhausts all 65,536 argument words of the mapper,
including ignored high bits, checking the complete return value and r1.
The retained C game/menu policy tests pass. Actual-ROM SD-score tests exercise
both players, initials, re-entry, difficulty tables, reset persistence, and
all eight mapped buttons. Test input adapters translate the previous SNES A/B
fixture masks to the new NES-style layout. The headless rendering fixture
selects the first serial button for the new kernel; older ROM fixtures retain
their ninth-bit start input. GPIO and debug-PC assertions account for CUzeBox's
internal PC cache flags.

## Budget and artifacts

Program is 61,284 bytes, 98 fewer than build 63, leaving 156 application bytes.
Fixed SRAM including alignment is 2,282 bytes, six fewer; 49 RAM tiles remain
and stack availability is 246 bytes against the unchanged 240-byte requirement.
The extra six bytes are insufficient for another 32-byte RAM tile.

The UZE remains 187,904 bytes, with the audio and four SD score sectors unchanged.
Video remains 160x184 at 60 Hz with 30 Hz logic/composition. Development build
is 64, v1 development; public UzeNet remains build 59. No updater VM or score
sector consolidation is included. Final evidence is in
`default/native/iteration193-verification.json`; the before-fork hashes and
original input sources are in `default/native/iteration193-kernel-before`.
Physical hardware is not tested.
