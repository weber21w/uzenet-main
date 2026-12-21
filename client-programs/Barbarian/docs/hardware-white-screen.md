# White-screen hardware investigation

The hardware report is for game SHA-256
`326bec6daf2467f95ed7f0fc3fd75ae81797e446a85f222b3acce72ec15b1d9e`:
white screen, music initially audible, Start audibly enters a fight, picture
remains white and music stops. A cold power cycle does not fix it. The cause
is not yet established, and the game ROM has not been changed by this probe.

The linked scanout passes its strict 17-clock audit. The additional
`tests/check_spi_transfers.py` passes 147 foreground cases at 17-clock device
latency, including command/address bytes, payload reads/writes, final chip
select, both banks, single-byte routines, and the actual SpiRamInit probe.
Evidence: `build/spi-17-foreground-audit.json`.

Earlier native tests forced 4 MiB of emulated RAM. Startup/menu/audio and all
resident regions now also pass with exactly 128 KiB (`SpiRamPagesMode=3`).
The startup and resident test defaults were corrected to this hardware size.
Evidence: `build/hardware-white/128k/results.json` and
`build/render50-resident-assets/results.json`. This does not establish that
the ROM works on hardware.

## Independent hardware probe

Run `build/hardware-white/diagnostic/BARBDIAG.UZE` from the same SD card, with
the original `BARBARIN.UZE` still present beside it. This diagnostic is silent.
It does not alter the game ROM or editable PNGs. Build it using:

```
wsl python3 /mnt/c/uzebox-master/demos/Barbarian/tools/build_hardware_diagnostic.py
```

The probe uses the game's raster timing, but initially makes all 16 palette
entries the same color. Therefore a failed SPI read returning 0xff cannot
hide the initial diagnostic color. Blue should appear first for about 1.5
seconds. A successful RAM test then shows green briefly, followed by the
unadorned Barbarian title artwork read from BARBARIN.UZE. Hold B or Start
while the title is visible to turn it green; release to restore the title.

| Final display | Meaning |
| --- | --- |
| Red | Single-byte SPI RAM presence/address probe failed |
| Magenta | 107-byte graphics RAM write/read comparison failed |
| Yellow | SD filesystem mount failed |
| Orange | BARBARIN.UZE could not be opened |
| Cyan | Game header or graphics data could not be read from SD |
| Title artwork | RAM tests and direct SD-to-framebuffer title loading passed |
| White throughout, with no initial blue | Diagnostic video output itself is failing, or this diagnostic did not boot |

The RAM burst test exercises eleven addresses across both 64 KiB banks,
including the actual runtime, sprite, music, menu and rollback areas. It
reads each title row back and compares it before enabling final scanout.
It does not reproduce the full game's concurrent music/graphics traffic.

`tests/check_hardware_diagnostic.py` passed the 128 KiB/title path, deliberately
absent RAM (red), and missing game file (orange), including the Start response.
Reports and screenshots are alongside the diagnostic ROM. These tests check
the diagnostic's behavior in the native emulator; the physical result is
still needed to narrow the failure.

## Magenta result and explicit sequential initialization

The first physical diagnostic stopped on magenta: SD mounting and the
single-byte RAM address probe passed, but a 107-byte graphics burst comparison
failed. This narrows the failure to burst operation; it does not yet identify
whether the graphics write, read, or chip addressing mode was responsible.

The local kernel had never explicitly written the RAM mode register. Its
single-byte probe can succeed in byte or page mode, although the framebuffer
and asset transfers require sequential addressing. Both SPI RAM initialization
entry points now issue WRMR (`0x01`) with sequential mode (`0x40`) before their
address tests, as specified in the
[Microchip datasheet, sections 2.5–2.6](https://ww1.microchip.com/downloads/en/DeviceDoc/20005142C.pdf).
This is a startup robustness correction and a candidate fix for the hardware
symptom. Hardware confirmation is still required.

New game SHA-256:
`0d80af632190e5a6c0f3bb71074cddd2971118e715c4f8f17d04efe6c329eb8b`.
New diagnostic SHA-256:
`2852eb70a6a1ce6f6e343c7e9c58f13d662d83f3d71c735e84372491d3a950dd`.
The game remains a testing build with BTN_Y enabled. No artwork was imported
or regenerated from the Amiga source. Flash usage is 61,406 / 61,440 bytes;
static SRAM and the SPI layout are unchanged.

The strict foreground model now covers 155 cases, including initialization
from byte, page and sequential modes followed by real 107-byte graphics
write/read comparisons. All pass with at least 17 clocks. The 36-case linked
scanout audit also passes with unchanged DAC/HSYNC timing. The revised native
diagnostic passes its 128 KiB/title, absent-RAM and missing-file cases.
Evidence uses the `hardware-white-sequential-*` build logs and the same JSON
report paths described above. The earlier ROM/diagnostic remain archived
under `build/release-audit-20261029/testing-candidate` and
`build/hardware-white/diagnostic-before-sequential-init` respectively.

## Text diagnostic 3

The user also reported a green-looking screen when resetting the flashed
diagnostic without its SD card. This can be the yellow/green SD mount failure
color, so it does not establish that removing SD makes RAM bursts succeed.
The physical failure after explicit sequential initialization is unresolved.

`tools/build_hardware_text_diagnostic.py` now builds
`build/hardware-white/text-diagnostic/BARBDIAG.UZE`, SHA-256
`facd6ff499501349003d8f11d63c4ddb7d63e4ede87abc68eb13b93c73f5327a`.
It uses the stock Mode 1 text raster, internal SRAM VRAM, and a flash font.
The results remain readable even when SPI RAM is absent or malfunctioning.
It does not change the game ROM or artwork.

It displays mode-register reads, SD chip-select state (`40` means high), and
the single-byte RAM probe, then checks eleven locations using five paths:

1. Polling-based writes and reads, waiting on actual SPIF completion.
2. Game assembly writes and polling-based reads.
3. Polling-based writes and game assembly reads.
4. Game assembly writes and reads.
5. Stock kernel bulk writes and reads.

The complete matrix runs before and after SD initialization. A failure prints
the first failed address, byte index, expected byte (`W`) and read byte (`R`).
The probe then checks the game file/header and repeats a game assembly RAM
comparison after an SD read. It does not play or stream music. A missing SD
card leaves the RAM results visible and prints an explicit mount error.

The native emulator verified all ten matrix results passing with 128 KiB RAM,
all ten failing with RAM disabled, and readable PASS/FAIL text in both cases.
Evidence: `build/hardware-white/text-diagnostic/test-results.json` and the
`128k/screen.png` and `no-ram/screen.png` previews.

The stock Mode 748 mode-4 example is a useful reference:
`kernel/videoMode748/examples/mode4/main.c` in the workspace root initializes
SD with FS_Init, copies bitmap data from flash using SpiRamSeqWrite routines,
then displays it without further SD reads. The game uses a custom transfer
path and a 1 KiB SPI ring for streaming SID register data from SD. Its SFX bank
is resident in SPI RAM. Music is not involved in any of the hardware probes.

## Physical diagnostic 3 result and stock-transfer replacement

The user's diagnostic photograph shows identical results before and after SD
initialization: mode `40`, SD CS `40`, single-byte probe PASS, polling/polling
PASS, all three game-assembly combinations FAIL, and stock/stock PASS. The
first failure is address `00000000`, byte `00`, expected `0C`, read `FF`.
SD mount returns `00`; opening the game and reading its header both pass.
The assembly RAM comparison after an SD read fails as well. The photograph
therefore isolates the custom transfer path; it does not implicate music or
require SD initialization to trigger the failure.

The custom helper had 17-clock OUT-to-OUT intervals; the stock path has 18.
The earlier model accepted the former and consequently missed the hardware
failure. The exact electrical cause has not been measured on a logic analyzer,
but the working stock path provides a concrete reference for the correction.

`BarbGraphicsRead` and `BarbGraphicsWrite` now retain their graphics exclusion
guard and busy flag but call the stock `SpiRamReadInto`/`SpiRamWriteFrom`
assembly, widening their byte count to the stock 16-bit ABI. The failing
custom loops and address helper were removed. Scanout command/address writes
now also use 18-clock intervals. Preparing the command in the preceding row's
tail, using the cached kernel pointer directly and making the nearby HSYNC
call relative preserve the existing DAC and HSYNC timing. Non-networked
scanout uses matching wait slots.

Game SHA-256:
`8d671fcf29f8eb7a507dd6ab71f1788f2dd9dc7da0d5c5028a66515c3697ea5b`.
Text diagnostic 4 SHA-256:
`307a3224c712bcb9b73bbc6e747c0dab97e866176fab0fb7412670aa7b04a8f0`.
The old game is archived in `build/hardware-white/before-stock-transfer-fix`.

The revised foreground check passes 155 cases with a minimum 18-clock OUT
spacing and 17-clock read sampling. Running that stricter check on the
archived failing ROM rejects its first 17-clock header interval, providing
a regression control (`hardware-white-stock-negative-control.log`). The
linked scanout audit passes all 36 networked cases plus six non-networked
cases, with exact expected pixels and unchanged DAC/HSYNC timing. Diagnostic
4 passes its native 128 KiB and disabled-RAM checks. The corrected game still
requires a physical hardware retry.

The complete burst comparison also passes 1,800 cases, including 780 with
synthetic interrupts/raster ownership, with correct memory, ABI and busy/CS
ordering (`build/asm-graphics-check.json`). The first native startup run
passes menus, audio and every panorama, then encounters an outdated HUD
oracle expecting steel in the margins and center gap. That contradicts the
existing black-margin HUD behavior requested earlier. The expected pixels
were corrected in `check_startup.py` and `check_hud_asm.py`; no product HUD
code was changed. The linked HUD check now passes all 114,920 cases, including
both framebuffer copies and the staggered update schedule. The native
scrolling/HUD recheck uses `hardware-white-stock-scrolling.log` and
`build/hardware-white/stock-scrolling/results.json`.

That native recheck passes all five backgrounds at three camera anchors in
both framebuffers, smooth camera following, staggered HUD copies, unchanged
frame retention and world-space blood. It records zero music underruns and
190 untouched stack bytes. Menus and native audio pass in the preceding run.
`build/hardware-white/stock-transfer-validation.json` ties the current proofs
to the game and diagnostic hashes. Both updated ROMs were copied to D: and
verified by SHA-256; a physical retry is pending.
