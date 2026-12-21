# HSYNC boundary and interrupt timing correction

The SPI-corrected ROM worked on hardware, but the user reported top-of-picture
skew and irregular sync at render entry/exit and during foreground time.
The prior scanout tests compared relative timing using a fixed 240-clock
HSYNC stub. Executing the actual linked `hsync_pulse` measures **258 clocks**,
including its wrapper and RET. The middle raster lines were already correct;
the old relative comparison did not establish correct frame boundaries.

Native emulator logic-analyzer captures reproduced these periods:

| Interval | Before | Corrected |
| --- | ---: | ---: |
| First rendered line | 1830 clocks | 1820 clocks |
| Middle rendered lines | 1820 | 1820 |
| Last software-generated interval | 1816 | 1820 |
| Return to timer-generated HSYNC | 1814 | 1820 |
| Equalization interval | 910 | 910 |

The custom mixer's 240-clock budget exceeds the stock kernel's 230-clock
entry compensation allowance. Advancing the scanout entry wait by ten clocks
and extending the final software wait by four corrects both boundaries.
The linked scanout check now measures the real HSYNC routine, asserts every
line period is 1820, checks the intended phase changes, and verifies unchanged
pixel values, camera addresses, SPI payload and DAC phase relative to HSYNC.

The VSYNC recovery interrupt also sampled TCNT1 at `0x27` on its fastest
relaxed-vector entry. Its jitter compensator assumes `0x28..0x2D`, so that
sample crossed the modulo-eight boundary and generated a six-clock early
edge. One entry NOP puts the sample into the calibrated range. Native captures
now show only the expected 136-, 68- and 774-clock low-pulse widths.

## Interrupts remain enabled for game/network updates

The old main-loop counter read/reset and input-latch consumption used atomic
blocks. The UART SDK's flow convenience function also used CLI, and the
kernel's UART blanking tail explicitly masked interrupts. These explicit
masks have been removed from the game/input/UART paths.

`BarbSyncSafe` instead checks the live Timer1 compare-A deadline and, when
enabled, compare B. It waits with interrupts enabled until a compound update
has enough time to finish before either interrupt. The UART tail uses this
check when entered with interrupts enabled after VSYNC callbacks; ordinary
interrupt execution already has the AVR's normal interrupt-entry protection.
Compiler-generated stack-pointer protection and normal startup/reset/EEPROM
instructions remain; the change does not claim that every CLI in the binary
has been removed.

The linked slot test covers 3640 timer phases and 300 UART-tail cases. It
leaves at least 165 clocks after the check returns; the UART tail takes at
most 124 clocks and the unmasked flow routine at most 27. It verifies that
the operations do not cross either timer deadline, preserve registers/SREG,
and contain no explicit masking. The CLI-wrapped SDK helper is no longer
linked.

## Validation and artifact

Current testing ROM SHA-256:
`34a76b6b9fa82776a31475f80ba097d427a6f94866dee6ebc5224e97c64312b7`.
It was copied to `D:\BARBARIN.UZE` and verified. BTN_Y boss testing remains
enabled. All 107 editable resource PNG hashes are preserved.

Evidence under `build/`:

- `hsync-before/` and `hsync-final/`: real SYNC/Timer1 event captures for the
  title, fight and foreground-only execution. Corrected full-line periods
  are exclusively 1820 clocks; half-line periods are exclusively 910.
- `sync-slot-checks.json`: timer-slot and UART-tail verification.
- `spi-17-scanout-audit.json`: 36 linked raster/UART/camera cases, with the
  actual 258-clock HSYNC routine and corrected boundary timing.
- `spi-17-foreground-audit.json`: 155 transfer cases, retaining at least
  18 clocks between OUTs and 17 before read sampling.
- `audio-check/three-mixer-checks.json`: 864 mixer timing/decoder cases.
- `hsync-startup/results.json`: menus, native audio and music passed with
  zero underruns and 217 untouched stack bytes in that run.
- `network-room/20261029-233451/results.json`: two native consoles pass
  three settled checksum comparisons and synchronized Back/Quit. Each
  console's online sync capture contains 1985 full-line intervals at 1820
  clocks and 144 half-line intervals at 910, with only expected pulse widths.
- `hsync-network.log`: 1536 deterministic rollback comparisons pass.

The corrected timing has been verified in the linked instruction model and
native emulator. A further physical hardware retry is still needed.

## Cost of the 18-clock write cadence

`build/spi-speed-costs.json` executes matched old/new linked foreground
transfers without interrupt preemption. The stock replacement adds exactly
13 clocks per read transaction and `byte_count + 12` clocks per write
transaction. Reads already used an 18-clock payload cadence; writes changed
from 17 to 18. At 28.63636 MHz, a 107-byte write costs about 4.16 microseconds
more and a read transaction about 0.45 microseconds more. Applying those costs
to the profiled graphics calls gives about 0.11–0.16 ms of extra transfer work
per composed frame in the tested movement/camera/wound/pose workloads. This is
calculated CPU overhead, excluding changes in interrupt and SD wait exposure.

`build/spi-speed-comparison.json` records matched native stress profiles with
12 timed evaluations per workload and both looping SFX lanes. Current composed
calls average 19.21 ms for movement (eight composed calls, four cached swaps)
and 25.80 ms for camera movement (twelve composed calls). Maximum composed
times were 27.00 and 65.57 ms, respectively. These small wall-time samples
include raster preemption and audio/SD service, so their differences should
not be attributed solely to the extra SPI clock. The current build does not
guarantee a 20 ms draw deadline. The displayed pixel cadence and full-line
period remain unchanged by the 18-clock transfer correction.
