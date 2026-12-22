# Build 169 audio loader in assembly

The sample-enabled native ROM no longer compiles `joust_audio.c`.
`tools/native_audio_load_avr.S` owns startup, progress rendering, and the
SD-to-SPI copy and CRC16 readback. The loader continues to use the resident
Bootloader 5 FAT entry points and the borrowed tile stack. The two audio
voices and backend flag retain their existing sizes. All five generated
sample and synth tables match build 168 byte for byte. The previous C is
preserved in `docs/reference/audio_loader_build168.c.txt`.

CUEX verified boot and playback from the production sample pack, synth
fallback without a resident loader or SPI RAM, and CRC rejection when the
last audio byte is changed. The corruption fixture now targets the audio
payload rather than the padded cartridge's final score-sector byte.
An offline build also copied a 131,072-byte pack, covering the final full
sector at index 255.

Program size fell by 120 bytes to 60,418, leaving 1,022 bytes free before
the appended payload. The single padded `default/JOUST78.UZE` contains
all runtime assets. Video remains at 60 Hz with 62 RAM tiles and the
176-byte stack reserve. Both Room peers need build 169. Published build
remains 147.

See `default/native/iteration299-verification.json` for verification.
