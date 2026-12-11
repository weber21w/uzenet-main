# UzenetRadio build 7 validation

Published to uzenet.us Radio entry 7 on 2026-10-24.

- ROM SHA256: `cabd1dee99953996f7bde671236b9849bb3856ecb4749fc086e27e21823ae6ec`.
- Public `/api/roms/7/download` matches the locally built ROM.
- Application flash: 58,566 bytes; 2,874 bytes below the 60KiB bootloader boundary.
- Static SRAM: 3,673 bytes; 423 bytes linked headroom. Minimum enforced: 256.
- Compiler shares function prologues and disables opportunistic small/once-called
  C function inlining. The scanline mixer assembly and baud rate are unchanged.
- AVR host suite passed, including decoder, layout/bank boundaries, bootstrap,
  editor/input integration and negotiated server contract.
- Server suite passed. New credit test covers initial credit, 75% target,
  in-flight accounting, cumulative counter wrap, blocked-worker cancellation
  and legacy delivery.
- Headless Edge tests on the deployed server: 128KiB and 4MiB, 75 seconds each;
  final ROM with its default 2MiB hint, 40 seconds. Each reached 4-bit/60Hz
  spectrum with zero underruns, packet drops and local service restarts during
  playback. The final ROM additionally expires old cross-source input stamps
  before the 8-bit frame counter wraps.
- Three Down presses advanced exactly three stations. Three Up presses returned
  to station zero without changing the curated list. Spectrum maximum controls
  passed 30/15/off/60; synthetic low-buffer reports reduced audio to 2-bit/15Hz
  and then 1-bit/off. Simulated WebSocket disconnect recovered through bootstrap.
- Live station reserve remained around 48–52KB during these tests: its source
  supplies approximately real-time audio. These runs do not demonstrate filling
  75% of a 2MiB/4MiB chip; the server permits paced catch-up when source audio is
  available and credit permits it. Credit ceiling behavior is tested separately.
- Status/list/header/diagnostic/footer rows are staged before committing changed
  VRAM cells. Unchanged lists and controls are skipped. Display is 86x25 tiles,
  with six visible station rows and adjusted mouse hit regions.
- Physical hardware and faster UART are not validated. Keep 115200 enabled.

Build, deployment and browser logs: `C:/uzenet-master/build/radio-buffer-ui/`.
Remote release: `/home/ubuntu/releases/radio-buffer-ui-20261024/`.
