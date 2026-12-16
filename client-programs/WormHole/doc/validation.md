# Validation — 2026-12-16, SPI RAM build

Hardware-test candidate: `default/WormHole.uze`. The ordinary desktop
`wormhole send` and `wormhole receive` commands are supported without the
legacy launcher or special listener/chunk-size flags.

- Linked program: **61,298 / 61,440 bytes** before the bootloader.
- Static internal SRAM: **2,612 / 4,096 bytes**.
- Required external RAM: **128 KiB**, advertised as two banks in the UZE header.
- Package: **61,967 bytes**: 512-byte header, padded 60 KiB program area and
  15-byte dependency payload. Linked ELF size, program CRC, padding, header and
  payload equality pass the packaging checker.
- SHA-256: `dffacd91178ced80def00f1ee716a9a8288f2e4c3f7731697bb9af7b1d5976fc`.

Passed checks:

- Actual FatFs R0.09b on disposable FAT12, FAT16 and FAT32 images: exact
  contiguous reservations at zero/sector/cluster boundaries and above 64 KiB;
  saved bytes and logical sizes; rejection when only fragmented space fits;
  OFF-mode fragmented writes; abort and transient block-I/O error cleanup;
  preservation of an existing file. Address/undefined sanitizers pass and
  all three final images pass read-only `fsck.fat` with no lost clusters.
- Host crypto, entropy, mailbox JSON, Transit, file-control, WebSocket and
  UzeNet regressions, including the shared PAKE workspace and SPI-backed records.
- AddressSanitizer and UndefinedBehaviorSanitizer on both the host suite and
  the desktop/SPI interoperability tests, with warnings treated as errors.
  Leak detection was disabled because the execution environment uses ptrace.
- 50 C/Python SPAKE2 cases, 50 C/libsodium SecretBox cases, 50 Transit
  key/handshake cases and 200 encrypted record vectors.
- The installed, unmodified desktop client's normal 16 KiB FileSender and
  Connection record code interoperates with the SPI-backed C receiver for a
  **131,075-byte file**. All bytes and the returned SHA-256 ACK match.
- The C sender's records decrypt with the ordinary desktop Connection, and
  its receiver-key SHA-256 acknowledgement is accepted by the C sender.
- Real desktop hint construction with 20 normal interface addresses, plus
  the relay hint, fits the banked mailbox path without `--no-listen`.
- Long and Unicode desktop filenames, complete WebSocket messages, empty
  ping/pong, coalesced frames and binary data pass the SPI/ESP simulation.
- A full **131,072-byte encrypted packet** authenticates and decrypts across
  both RAM banks. This includes a record crossing the AVR's 16-bit length
  boundary. Oversized packets, forged ciphertext and replayed nonces fail;
  affected data is not written to the file callback.
- Actual AVR instructions: production kernel startup, entropy collection,
  SD initialization and RAM probing reach the standard-client Send/Receive menu
  with contiguous receive ON.
- Actual AVR instructions: PAKE derives the reference master key. Peak
  standalone stack is **1,265 bytes**. Static SRAM plus this peak plus a
  **128-byte application/interrupt allowance** totals **4,005 bytes**.
- Actual AVR instructions: file callbacks cover 0, 1, 512, 513, 65,536 and
  70,000 bytes, SHA-256 ACKs and storage failures. Peak standalone stack is
  **499 bytes**.
- Actual AVR instructions through the kernel's SPI assembly and a 23LC1024
  device model: presence probe, mode-register setup, zero-length I/O guards,
  bank crossing, full-chip authenticated decryption and tamper rejection pass.
  The final SPI backend's peak standalone stack is **648 bytes**, including
  completion-flag cleanup before sharing the bus with polled SD routines.

The tests use simulated UART/ESP, SD and SPI devices. Desktop interoperability
uses the installed client's actual serializers, file producer, record crypto
and decoder, without a live relay or physical board. It does not establish
Wi-Fi/electrical timing, physical SD writes or startup entropy quality.

First hardware checks should use an ordinary desktop client and a 1-byte
file, then 512 bytes, 16 KiB, and a complete padded UZE. Check the desktop
SHA-256 result and repeat after an induced connection failure, confirming that
the failed destination and reservation are removed. Test a fragmented card:
ON must reject an offer without a large enough contiguous free run; X toggles
OFF to permit fragmented allocation. Card errors or power loss may prevent
cleanup; only the completion screen indicates success.
