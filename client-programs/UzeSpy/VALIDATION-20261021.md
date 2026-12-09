# UzeSpy updater and Radio validation — 2026-10-21

The development copy is `C:/uzenet-master/client-programs/UzeSpy`.
The older `C:/uzebox-master/demos/UzeSpy` copy was not changed.

## Build and hardware bundle

- AVR program: 59,024 bytes; linked SRAM: 3,454 bytes (642 bytes remaining).
- Padded UZESPY.UZE: 61,952 bytes, SHA-256
  `0fec8febc2581f48fb586060bf5d4cfe9f5811124fe0b005fed46baf60bae929`.
- ESPSETUP.UZE: 4,256,768 bytes, SHA-256
  `bf078d75b687cef2dc38cf6bd48d9aa495f680e100f5a9d8443887e3c3e388fb`.
- Initial SD bundle: `default/UZESPY-20261021-SDTEST/`, also available as ZIP.
  It includes UZESPY.UZE, UZRECOVR.UZE, UZUPD.JRN and the complete ESPSETUP.UZE.
  Do not overwrite an active recovery journal with this initial-install bundle.

Physical hardware testing remains pending. The account needs Radio and updater
permissions, and its ESP must have a linked certificate and saved server tunnel.

## Automated checks

- `make host-test`: passed decoder comparisons at all four bit depths, long PCM
  ring wrap, UI/protocol commands, current updater wire format, complete large
  transfers, ordinary/v1 recovery, CRC/error/timeout handling, pinned retry
  identity, SD/SPI transaction exclusion, flash/SRAM guards and strict C syntax.
- AddressSanitizer/UndefinedBehaviorSanitizer: Radio and updater passed.
- ROM service suite: passed existing whole-file GET, bounded GET, invalid ranges,
  full 32-bit sizes and maximum-length catalog entries.
- Room suite: passed certificate login/revocation, radio flow, matchmaking,
  scores/Elo and MegaBomber protocol regressions.

## Native AVR cartridge with real local services

Tests ran the linked AVR cartridge in CUzeboxEX with private Room, Identity,
ROM and FFmpeg Radio services, mutual TLS, disposable accounts and SD files.
Network pacing was the production default, 10 ms per 64 data bytes.

Evidence directories are relative to `C:/uzenet-master/build/uzespy-services`:

- `20261021-054540`: actual audio playback for 30 seconds, zero recorded packet
  drops and underruns, pause/resume, server Stop acknowledgement, and successful
  handoff to the first 64 KiB SD write with 100 ms/sector write-busy timing.
  Audio output was non-silent (sample range 69–189). Screenshots are included.
- `20261021-055149`: ordinary UzeSpy self-update passed. Installed image and
  recovery copy matched the source; journal was zero after normal emulator
  shutdown. Minimum observed unused stack area was 237 bytes.
- `20261021-054612`: complete 4,256,768-byte ESPSETUP transfer and AVR SD readback
  CRC passed, with status `UPDATED + COMPLETE FILE VERIFIED`, zero UART errors
  and a byte-identical host target file. This run used an older test harness:
  its final host journal assertion ran before the emulator flushed stdio and
  failed. The harness now sends QUIT and waits for normal exit before inspecting
  host files. The full transfer was not repeated solely for that harness change;
  the ordinary update and separate short large-file run check persisted cleanup.
- `20261021-060500`: the corrected harness passed a 131,584-byte private large-file
  fixture (two full 64 KiB windows and a 512-byte final window). The SD image
  matched, the recovery ROM remained intact, and all 512 journal bytes were zero
  after normal shutdown. UART errors were zero; minimum observed unused stack
  area was 215 bytes. This shortened fixture was never booted or published.

## Live server

The matching Room monotonic-clock fix and ROM bounded-GET/catalog fixes were
deployed to uzenet.us from `/home/ubuntu/releases/uzespy-20261021`.
Previous installed binaries are retained there in `previous-bin/`.
Room, ROMs, Radio, Identity, Lichess and Scores were active after deployment;
all four sidecars reconnected and `/api/config` returned HTTP 200.
Deployment hashes are recorded in `build/uzespy-live-baseline/deployment.json`.

The live official ROM catalog was empty at this check. No ROM was published by
this task: releases must be added/published before hardware can list or download
them from uzenet.us. Service changes retain compatibility with legacy GET clients.
No Git commit or push was performed.
