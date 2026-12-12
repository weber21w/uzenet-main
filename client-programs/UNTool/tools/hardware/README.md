# Physical ESP8266 stock-AT regression bench

These tools use an AVRISP mkII to load/run an ATmega644 fixture and a Siglent
SDS1104X-E to observe its UART and boot pins. A separate USB-UART adapter is
not required. These are bench tools, not features in the public UNTool ROM.

Probe mapping:

| Channel | Signal |
| --- | --- |
| CH1 | ESP TX to ATmega RX (observed ROM replies) |
| CH2 | ATmega TX to ESP RX (observed ROM requests) |
| CH3 | ESP reset, ATmega PD3 |
| CH4 | ESP GPIO0, ATmega PA7 |

The UART channels above were identified from valid ROM request/reply packets;
they were reversed relative to the initially stated mapping.

The current fixture deliberately accepts only a physical 4 MiB ESP8266, checked
by JEDEC capacity before flash operations. It does not simulate a 1 or 2 MiB
module, and a successful run cannot establish physical coverage for those sizes.

## Preserve the hardware first

Read and independently verify the AVR's complete flash and EEPROM. Read its
fuses separately. Do not accept repeated-byte reads as a backup. Preserve its
original bytes at `0xF000..0xFFFF` in any ISP upload, and leave fuses unchanged.
Keep all backup files private. ESP backups and decoded UART captures may include
Wi-Fi passwords, certificates, private keys and session data. Never publish a
bench `.uze` after its recovery area has been written.

Avrdude 6.3 can trim trailing `0xFF` bytes from a raw AVR read (65,508 bytes
was observed for the 65,536-byte address space). After two successful independent
reads match, normalize the omitted FF tail before extracting the bootloader.
A short output file alone is not evidence that the two reads differ. Compare
the normalized result to a previously verified image when available.

The December 12 console had a valid BL API 5.0.12 image but high fuse `D3`,
which bypassed it on reset. A separately requested repair enabled BOOTRST
(`D2`) and verified unchanged flash, EEPROM and other fuses. Preserve this
new fuse baseline in later bench work; restoring historical `D3` would disable
the boot menu again. The on-screen API version checks the flash header, not
the reset fuse.

## Standalone stock 1.7.4 test

The directly attached ISP interfered with SD access on this console. For local
tests, generate a **new** private fixture with `prepare_bench.py
--local-stock-test --filename AT17TEST.UZE --output <new-directory>` plus the
usual pinned esptool and stock-fixture arguments. Build with that directory as
`BENCH_BUILD`, then stage the resulting padded ROM as **AT17TEST.UZE**, alongside
the current self-contained **UN_TOOL.UZE**. Never overwrite an existing recovery
file or copy a newly blank recovery area over a committed backup.

With the ISP console connector disconnected, boot **Stock AT 1.7.4 test**:

1. **A / Prepare backup** reads all 4 MiB of current ESP flash, verifies the
   streamed digest and independently rereads the SD copy before committing its
   backup marker. A reusable backup must match the current physical chip and
   its complete current flash; an older valid backup alone cannot authorize
   installation. A mismatch stops without replacing the backup or ESP firmware.
2. At **Full 4 MiB backup verified on SD**, **A / Flash stock** installs the
   pinned official 1.7.4 image. **B / Cancel** leaves ESP flash unchanged.
3. The fixture verifies every flashed range, then checks the running AT version
   at 115200. A written image without the expected runtime reply is a failed
   verification, with its stage retained on screen.
4. **B / Load UNTool** starts the production ROM. Check the stock version and
   absence of the custom TLS identity, then exercise **Install Uzenet FW**.
5. The standalone menu's **Y / Restore backup**, followed by **A / Restore**,
   restores the complete captured ESP image and verifies its full-flash digest.
   **X / Read-only ROM probe** does not erase/write ESP flash.

Every operation keeps its inputs and recovery region inside one padded ROM.
The test ROM becomes private as soon as backup completes. It must not be
published or shared, because the recovery area includes Wi-Fi and PKI data.
No AVR ISP flash or fuse operation is needed for this standalone sequence.

`prepare_bench.py` consumes the previously downloaded official stock fixtures and
the pinned SDK's esptool source. It verifies source files against their recorded
provenance, extracts Espressif's RAM flasher stub, and generates the dependency
and C headers. It includes the normal UART 1.7.4 and 1.7.0 images, with the vendor
1024+1024 NonOS layout for 4 MiB flash: boot at zero, user1 at `0x1000`, blank
at `0xFE000`, init data at `0x1FC000`, blank at `0x1FE000`. Only the boot image's
flash-parameter bytes change to DIO/40 MHz/16 Mbit-C1 (map 5). These binaries
register map 5 even on a physical 4 MiB chip; map 6 causes a partition mismatch.
The ISP fixture translates the first staged file's old parameter addresses and
boot byte at write time, preserving its existing private recovery region.

Build alongside `default/Makefile`:

```
make -C default -f Makefile -f ../tools/hardware/hardware-bench.mk \
  hardware-bench LAN_TERMINAL=1 UZEBOX_ROOT=../build/uzebox \
  CC=/path/to/avr-gcc BENCH_BUILD=/absolute/private/build/directory
```

The output is one padded **HWTEST.UZE**, using packrom's `dependency=` support.
All stock payloads and its preallocated recovery area live inside this file.
It needs no runtime data sidecars. Keep the normal public `UN_TOOL.UZE` on the
card for the actual UNTool regression runs; each ROM carries its own data.

## Fixture commands

The ISP writes a 16-byte mailbox at `0x700`: ASCII `UZBENCH`, an action,
its bytewise complement, `0xA7`, then six zero bytes. Full eight-byte EEPROM
pages are patched so unrelated EEPROM bytes remain untouched:

| Action | Operation |
| --- | --- |
| 1 | Back up all 4 MiB of ESP flash into HWTEST.UZE; verify its digest from SD |
| 2 | Install and readback-verify stock AT 1.7.4 |
| 3 | Install and readback-verify stock AT 1.7.0 |
| 4 | Restore and readback-verify the complete ESP backup |
| 5 | Read-only ROM sync/JEDEC/OTP, RAM stub and boot-sector digest probe; no SD required |
| 6 | Read-only full 4 MiB digest; no SD required; host requires `--expected-md5` |

The fixture consumes the action before running, preventing a result read/reset
from repeating a flash operation. Results start at `0x710`: four-byte completed
byte count, phase, result. Phase `0x80` and result `1` mean success; phase `0xFF`
is failure and result records the phase at which it stopped. Public flash ID is
at `0x720`; public boot digest for action 5 is at `0x734`. The current ISP fixture pulses ESP reset low for about 0.5 seconds at completion,
distinct from its longer ROM-entry reset. The first staged SD
fixture used a GPIO0 marker; fixed-offset payloads remain compatible with the
updated application loaded by ISP.

The diagnostic fixture deselects the SD and SPI RAM before mounting. Its SD
driver retains the kernel's initialization sequence, then reduces the runtime
SPI clock to F_CPU/8. This tests whether loading on the shared bus contributes
to cold-start failures; it is not a production clock change or a proven fix.
Mount FRESULT is recorded at `0x71B`, disk initialization status at `0x790`.
The first 32 initialization command/response pairs are captured in RAM, then
copied to EEPROM at `0x7A1` (count at `0x7A0`). No EEPROM writes occur inside
the SD command exchange. `instrument_diskio.py` adds only that trace to the
kernel driver; the standard CMD0 idle-state check remains unchanged.
`archive_recovery.py` independently copies and validates the complete recovery
image on the host before further experiments. Updating the SD application's
first 61,952 bytes must preserve every appended payload and recovery byte.

In this physical setup, SD initialization returned all-zero command replies
with the ISP connected. The user subsequently observed the recovery file
readable after powering off, disconnecting the ISP target cable, and powering
on. This implicates the connected programming setup but does not isolate an
electrical cause. Do not repeat automated ISP-driven SD actions until that
interaction is understood.

With no valid one-shot mailbox command, the private fixture now offers only
**A: Read-only ROM probe**. It does not open SD or restore flash from a local
button. The earlier standalone restore control was temporary; it is no longer
the default. `run_action.py` refuses backup/stock/restore actions unless
`--isolated-spi` explicitly identifies a separately verified isolated shared bus.
`run_matrix.py` has the same preflight guard. The directly attached ISP on the
observed bench does not satisfy that condition. Read-only probe/probe-full
continue to work without SD.

ROM entry now records only the public ROM boot-mode digit at `0x793`, GPIO0
pin samples at `0x794/0x796`, reset-time PIND at `0x795`, and retry index at
`0x797`. It listens for the public boot banner at 74880 before changing to
115200, and retries synchronization once with a longer reset hold. This has
been built/timing-checked; repeated cold/warm physical results remain pending.
A completion pulse means an attempt ended, not that it succeeded. Never read
ISP while an operation may be active.

The initial standalone restore wrote all 1,855,488 bytes from the 453 nonempty
sectors, then failed at the final ROM synchronization step (stage 7,
diagnostic 1). After a physical power cycle, action 6 independently read the
whole-flash digest successfully and matched the archived original. This
confirmed the restore without another erase or write. A failed synchronization
is not evidence of a digest mismatch. Preserve that distinction in reports.

Action 6 stores its digest at `0x734`, like action 5, and reports 4,194,304
completed bytes. `run_action.py probe-full --expected-md5 ...` requires both
successful readback and equality to the supplied original digest. Verify the
reported chip identity against the original backup result as well.

`--native-reset` uses production `EspBootFlash()` reset/probe behavior. The
private `bench_hw.c` cancels only a failed probe's interactive retry prompt;
reset timing and UART protocol remain the production code. Native profile
results leave the separately captured boot-mode/pin fields null.

`--idle-high` is an experimental, read-only UART comparison. It holds the TX
GPIO latch high while the UART is reconfigured. It is not a production change
or a demonstrated cure for the intermittent synchronization failure. In the
December 12 four-run comparison, both diagnostic/native reset profiles passed
with idle-high off and on; all full-flash digests matched the original. An
earlier diagnostic attempt entered ROM mode 1 with GPIO0 low but failed sync.
The post-ESP-flash failure was not exercised by these read-only tests.

For probe-full, distinguish `full_flash_read_succeeded` from checksum equality.
An expected-hash mismatch after a valid read can mean settings changed since
that backup; it is not a ROM synchronization failure. SD fields are null when
the operation did not use SD. Scope captures and EEPROM snapshots remain private.

The current bench source keeps HWTEST.UZE open between accesses so ascending
seeks reuse the current FAT cluster. The earlier standalone restore reopened
the file for every 1 KiB packet, repeatedly traversing its cluster chain.
The cursor fix was built and timing-checked, but not used in that restored
hardware run. Production source remains unchanged. The native UNTool 1.7.4
and 1.7.0 startup/installer matrix has not yet run successfully on hardware.

Actions 2 and 3 refuse to erase without a committed backup for the same chip,
and independently verify that backup and all source digests before the first
erase. Action 1 never overwrites a previously committed backup. Backup capture
uses one 128-byte read window at a time, pausing the ESP while the AVR writes SD.
The stream MD5, stub digest and independently reread SD digest must agree before
the backup is committed. Restore verifies the SD copy before writing and the
entire ESP flash afterward. MD5 here detects transfer errors; it does not
provide authenticity. Original source SHA-256 values are in the build manifest.

Always inspect a stopped operation before continuing. An interrupted install
can leave an unbootable ESP application; its ROM recovery loader remains the
recovery path. Restore the original AVR flash and EEPROM after the bench run.

## Capture and timing

`siglent_scope.py` uses PyUSB and reads the complete declared USBTMC reply,
including tails and zero-length USB packets. The scope's Linux USBTMC path was
observed to abandon partial replies. On firmware 8.1.6.1.35R2, trigger-level writes
also require unattenuated values while queries report physical volts; the arm
command verifies the physical threshold. `TRMD SINGLE` arms directly; a further
`ARM` command was observed to stop it. `SAST?` is omitted from stopped-scope
snapshots because this firmware may not answer it there.

`decode_uart.py` retains raw bytes privately and prints only counts/digests.
Its Siglent calibration uses `(code * unattenuated_vdiv / 25 - offset) * probe`.
Use at least four samples per bit, preferably eight or more.

The fixture uses the production kernel, HSYNC-gated compiler/assembly wrapper
and UART service. It renders only 12 rows and borrows the unrendered VRAM for a
1 KiB transfer buffer. It does not mask interrupts around UART or flash waits.
Run `tools/verify_video_timing.py` on its linked ELF; it checks UART paths, mixer
and sync widths, and every reachable CLI gate. No public firmware or ROM is
modified by building these tools.

## Automated startup and installer checkpoints

`prepare_ui_bench.py` generates instrumented copies of `UNTool.c` and
`installer.c` in the private build directory. It does not edit either production
source. The startup fixture calls the real `setup_start()` and replaces its
stable input wait with an EEPROM snapshot. Automatic Remote Help is disabled
only in that fixture, without changing its saved SPI RAM state. The installer
fixture accepts the existing post-CRC, post-capacity preflight and snapshots the
real final installation report. UART probing, image validation, flash transfer,
post-reset firmware verification and rendering code are the production code.

`run_ui.py` requires a verified full ESP backup result before either fixture.
Each entry is one-shot; result reads cannot restart an installation. Screens
are stored in private EEPROM snapshots with a CRC and include the detected AT
version/baud and actual ROM erase/data acknowledgement counters. These are
instrumented builds, not byte-for-byte executions of the published `.uze`.

`run_matrix.py` exercises stock 1.7.4 and 1.7.0 on the physical 4 MiB module,
then restores and verifies the entire original ESP flash, restores the original
AVR bootloader/EEPROM and leaves public UNTool build 2026121005 loaded. It records
failures and attempts the ESP restore even if a test fails. Inspect any failure
before repeating an operation. Wi-Fi association, TLS setup, and other physical
flash sizes are outside this regression matrix.

`run_action.py` waits on the scope's reset pulse before reading result EEPROM.
Do not run another ISP process while an action is active. If the host wait times
out, the AVR is deliberately left running: observe its completion or display
before resetting it.
