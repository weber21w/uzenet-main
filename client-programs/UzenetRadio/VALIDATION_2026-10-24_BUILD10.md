# UzenetRadio build 10 validation

- Adds adaptive five- and six-bit ADPCM using the existing packet format and 15,720 Hz, eight-bit mono PCM output.
- Feature 0x1000 and a post-baud-switch Link command gate higher depths. Legacy feature masks and the 115200 fallback retain four-bit limits.
- Fast delivery is bounded by 14,000 tunnel bytes/s and, for depths 3–6, 17,000 decoded samples/s. Low-depth prefill and SPI-RAM buffer credits remain active.
- 640-byte RX ring; 24 tile rows / 192 scanlines; all nine station rows retained by sharing one border.
- Flash 59,464 / 61,440 bytes; static SRAM 3,829 bytes; linked stack headroom 267 bytes.
- 8,400 codec packets match the reference decoder across all depths and valid lengths. Client host tests and server tests pass, including legacy negotiation and an actual-sender catch-up rate regression.
- Linked AVR scanline timing tests pass with unchanged sync edges. Continuous wire-phase model peaks at 272 / 639 queued bytes over the rendered region.
- Public bridge playback with the candidate ROM: 120-second observation, automatic promotion to six bits, zero UART faults, drops or underruns; 53,202 decoded bytes buffered at completion. Search, single-step navigation, pause/resume, volume, settings/back and stop passed.
- Synthetic two-tone RMS error (8-bit sample units): four bits 4.642, five bits 2.371, six bits 1.263. This is a synthetic codec comparison, not a listening test.
- Physical Uzebox validation remains outstanding.

Evidence: `../../build/radio-depth10/` contains the ROM, emulator test scripts, validation JSON, screenshots and release metadata. Server build/test evidence is retained in `/home/ubuntu/releases/radio-depth10-20261024/` on the deployment host.

The final bootstrap checks explicit UART_CUR ERROR replies before changing the AVR baud. An older-emulator rejection test successfully fell back to four-bit playback, with zero faults/drops/underruns; all controls also passed.
