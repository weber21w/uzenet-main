# Project layout

- `WormHole.c`: controller UI, RAM probe, SD browser/backend and transfer lifecycle.
- Root C/headers: active crypto, protocol and ESP/UzeNet implementation.
- `uw_store.h`, `uw_store_avr.c`: explicit 128 KiB SPI address/bulk I/O backend.
- `uw_store_json.*`, `uw_mailbox_store.c`: banked mailbox parsing and control extraction.
- `uw_secretbox.c`: contiguous and authenticated SPI-backed packet decryption.
- `default/Makefile`: real Uzebox ROM build, also invoked by root `make`.
- `assets/font_small.inc`: subset of the checkout SID demo's GPL font.
- `assets/payload.bin`: embedded package data, appended with `dependency=`.
- `tools/prepare_kernel.py`, `tools/prepare_sd.py`: private kernel/SD adaptations.
- `uw_sd.h`, `tools/prepare_fatfs.py`, `tools/fatfs_reserve.inc`: private contiguous
  receive allocator and failed-receive cleanup for FatFs R0.09b.
- `tests/test_sd_reserve.*`: real FAT12/16/32 image and allocator regression checks.
- `tools/check_rom.py`: linked flash/SRAM and padded UZE integrity checks.
- `tools/avr_smoke.py`, `tests/avr_*`: AVR instruction and SD/SPI device simulations.
- `tests/test_desktop_spi.py`: ordinary desktop client wire interoperability.
- `tests/`: host regressions using the root implementation.
- `src/`, `uzenet-uzebox-client-base/`: historical snapshots, not build inputs.

Build with `make`. Deploy only `default/WormHole.uze`. Use the normal desktop
`wormhole send` and `wormhole receive` commands; no launcher is required.
