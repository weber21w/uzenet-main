# UzeNet UART flow ownership

While UART RX is enabled, the video interrupt owns both open-drain PA7 and
the transport's READY byte. The foreground uses the volatile byte
`barbUartPause` to request a pause. The regular network poll no longer calls
`um_flow` or waits for a timer slot. A cancel clears the request while pumping
the reply, then disables UART service before calling the teardown routine.
Cancel borrows the request buffer only after the old packet is fully encoded;
the linked cancel routine uses register pushes and no stack-pointer IRQ mask.

The adapter's pre-UART GPIO handshake is unchanged. The Barbarian build wraps
the SDK fault path so a fault during active RX publishes only the phase; the
ISR releases PA7 and READY. With RX disabled, the SDK can release them directly.
The same 32-byte RX and 8-byte TX rings, RX reserve, one-byte resume hysteresis,
and allowance for in-flight bytes remain. The scanout path keeps its original
RX pressure check. It masks TX work if service was disabled at render entry,
with the same 24-clock TX slot and the same SPI, DAC and sync timing.

The non-nested sync tail services UART after sync generation. On the long
equalization pulse it runs before compare B, which raises SYNC independently.
A one-shot timer check allows work only while at least 256 clocks remain before
the earlier compare. B is armed only on half-lines and precedes A there.
An insufficient window skips service without waiting. The callback exit bypasses
UART and keeps I set through the final register restore, so it cannot run a
second service operation on an interruptible path. No UART code adds CLI;
normal AVR interrupt entry still clears I automatically. Existing timer guards
for unrelated foreground counter/input updates are unchanged.

Linked checks: 19,831 UART cases and 3,640 foreground timer phases, both compares,
exhaustive RX head/tail and forced/ready combinations, fault ownership and
disable-before-abort. Worst UART tail 158 clocks including return, plus 15
for the sync epilogue. A rejected slot takes at most 25 clocks plus the epilogue.
Scanout preserves exact linked pixel and HSYNC timing on both buffers at all
28 camera offsets, with an additional enabled/disabled TX check. SPI write/read
spacing remains 18/17 clocks; the mixer remains 240 clocks, 258 with its wrapper.

Emulator captures cover startup, title/menu, eight scene loads, combat, and
live two-console UzeNet. Accepted fall intervals are 910/1,820 clocks; low
widths are 68/136/774 clocks. The room fixture covers forced PA7/READY pause and
resume, synchronized pause/Back, and Quit through the cancel/disconnect path.
Physical hardware was not tested.

Both editions remain single padded 325,671-byte UZEs, with the unchanged
PackRom dependency payload. Deploy `default/BARBARIN.UZE` or
`default/BARBCENS.UZE`, retaining the name. Flash free: 38 bytes original,
2,634 censored; static SRAM 3,666 bytes; SPI RAM 80 bytes free. Both updated
ROMs have new UzeNet build fingerprints. Evidence is under `build/uart-owner/`
and the corresponding two-console room report under `build/network-room/`.
