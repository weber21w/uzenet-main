# Jump'n Bump private kernel

Build 60 trims this directory to **16 files**: ten retained upstream sources or
headers, the eight-bit controller reader, three hand-maintained assembly
startup/UART files, this guide and the original provenance manifest. The 306
unused upstream files are preserved in `../kernel-reference/unused-upstream.tar.gz`
with per-file hashes and both native/reference dependency scans in `PRUNED.json`.
No shared-kernel files were changed. Other upstream video modes now require an
external full kernel; the private kernel is for this game's Mode-18 build.

`startup.s` supplies `Initialize`, the watchdog-disable CRT stage and
`SetRenderingParameters`; `io_table.inc` documents all 25 original I/O writes.
Its flash-streaming loop saves 149 startup cycles. `uart_tx.s` implements the
64-byte transmit-ring `um_write` hook: 22 cycles accepted, 15 cycles full,
versus 25/19 in the retained build-59 reference (as `jnb_tx_put`; `um_write` now
adds a check for the delimiter, which opens and closes a frame). These are hand-written assembly,
included at the original positions in `assembly/support.s`. Production compiles
no C. `uzeboxCore.c` stays as a scalar/configuration reference, including the
stock controller reader used by the explicit reference configuration below.

With `JNB_AUDIO=1` the line interrupt runs the whole music stream, so a game frame
that takes too long cannot interrupt the sound. The UART runs at 298,295 baud
(UBRR 11), at most 1.9 bytes per scanline. The mixer has two 46-clock UART slots on
each of the 262 lines, equalizing lines included: a slot stores one received byte
(music in the sample ring, network bytes in `uart_rx_buf`), or sends one, or asks
the module for more music when 32 samples have been played. The foreground only
mixes sound effects into what has arrived.

Online, music and network frames share the wire, so PA7 must not be used to pause
the module: that would stop the music as well. When `uart_rx_buf` is full the
interrupt instead skips the frame that does not fit, to its closing delimiter.
Player updates repeat every tick and requests are retried. For the same reason the
game lets the module send an update in one piece (`JNB_NET_BATCH_CAP` 30).

`audio/jnb_stream.h` is the C
reference, `scanlineMixer/jnbStream.inc` the assembly; every build runs
`tests/run_stream_asm.py`, which compares the two line by line and checks that each
line takes exactly 135 clocks (136 on equalizing lines), and also covers `um_write`.
`tests/audio_feed_test.c`
(`make audio-test`) checks the feed: every line plays the next sample, offline
and online, and a lost byte is recovered from.

The sample ring is the last SRAM page (0x1000-0x10ff), so the stack starts at
0x0fff. The mixer uses GPIOR0-2 and the EEPROM and TWI data registers (EEDR,
EEARL, TWBR, OCR0B): an audio build must not use the EEPROM or TWI. The
end-of-field interrupt has a short form that saves ten registers only when
`process_music` has work to do. The two user vsync callbacks, never used by this
game, are left out, and referring to them no longer links.

The original full-snapshot history follows; the active tree is now pruned.

Build 55's default `JNB_ALL_ASM=1` uses native assembly for the remaining
kernel C utilities too, in `assembly/support.s`. The private C sources below
remain the configuration/reference path. That assembly unit preserves the
compiler's baseline instructions; it is not a hand-tuned kernel rewrite.

The build uses this directory through `KERNEL_DIR ?= ../kernel` in the game's
Makefile. `UZEBOX_ROOT` still locates the ROM packing utility, not kernel code.
It began as a complete 316-file snapshot of `C:/uzebox-master/kernel` (3,669,891
bytes). `UPSTREAM_MANIFEST.json` records those original contents. The unmodified
private copy rebuilt build 53 with the identical ROM SHA256
`c0c93414a830907efcb3841305c4b1cc8a7aa935be59f858ceb13cf063354446`.
Upstream is not automatically synchronized or modified. Existing copyright and
license notices are retained. `tools/vendor_kernel.py` creates a snapshot only
when this directory does not exist, protecting local customizations.

The first specialization is `JNB_CONTROLLERS_8BIT=1`, enabled by default:

- `controllers8.S` supplies both `ReadControllers` and `ReadButtons` in AVR
  assembly. Both SNES ports are sampled simultaneously with eight clocks and
  eight PINA reads, retaining B/Y/Select/Start/Up/Down/Left/Right bit positions.
- The explicit twelve-cycle settling delays from the stock reader remain.
  Interrupts stay enabled; the reader uses caller-scratch registers and no
  private SRAM or stack frame. GPIO writes affect only PA2 latch and PA3 clock,
  preserving SPI chip select, UART flow and other port bits.
- The two existing 16-bit button caches are retained, with high bytes cleared.
  `ReadJoypad` keeps its 16-bit return ABI and zero-extends the selected byte.
  Selector zero reads port 1; other selector values keep the stock port-2 rule.
- The first-byte B+Y+Select+Start reset chord (`0x0f`) remains on either port.
  Extended A/X/L/R bits are not sampled, including when testing that chord.
- This preset is for ordinary SNES gamepads. It does not perform device
  presence/type probing or support mice, multitaps and extended button words.
  `DetectControllers` is not provided in the eight-bit preset; the game never
  calls it. Relatching resets the serial register for each subsequent poll.

`make -W Makefile JNB_ALL_ASM=0 JNB_CONTROLLERS_8BIT=0 all` in `default/` selects the retained
stock C reader and full cached-word getter. The original reader/probe bodies
remain intact behind the configuration guard. Other kernel C routines remain
as references. The canonical production link no longer compiles them.

Reproduce the actual AVR GPIO/ABI tests with
`python3 tests/run_avr_controller8.py`. Its stock reference contains build 53's
linked C instructions with symbolic relocations, checked against that retained
ELF when available. Native instruction observers validate pulse counts,
sampling, settling times, cache guards, reset dispatch, both ports, ignored
upper bits, and caller/callee register contracts with a real timer ISR active.
This is emulator validation; physical hardware has not been tested.

Build 57 restores the build-55 `tools/build_spi_bulk.py` overlay: bulk data
writes and final chip-select hold retain the required 17 clocks. Build 56's
16-clock experiment is withdrawn following the user's hardware correction.
The kernel source is preserved and checked before applying the overlay.
`SpiRamReadInto` instruction bytes are unchanged. A proposed
read-ahead pipeline was rejected: an interrupt between starting the next
transfer and collecting the previous receive byte can lose data. The retained
code leaves interrupts enabled, preserves the original argument/Z registers,
and passes actual byte/CS/collision/guard tests with timer interrupts running.
