# Build 14: SD sound-bank boundary fix

The corrected build 14 ROM is `default/BARBARIA.uze`, SHA-256
`0df4a3dfc3b4197ede897691f54ec687b8d3e6ff1e780c6656934b82e7d9e4f6`.
Build 13 contains the loader error; build 14 replaces it.

`SDOFF_SFX_DATA` used `BARB_SPR_DATA_SIZE`, which is the 21,726-byte pose-data
length. The physical sprite file also contains 12,093 bytes of animation programs,
blood masks, palettes and startup data. Its complete length is 33,819 bytes.

| Item | ROM byte offset / size |
|---|---:|
| Sprite file begins | 133,632 |
| Pose-only end, incorrectly used for sound | 155,358 |
| Complete sprite-file end, correct sound start | 167,451 |
| Error | −12,093 |
| Resident effects bank | 50,609 bytes at SPI address 65,536 |

This loaded runtime/graphics bytes as the beginning of the sound bank and shifted
every later effect. Starting a decoder in those bytes or the middle of another
effect explains static and fragments of unrelated sounds. Sample IDs, the
per-effect directory, filtering and ADPCM encoding were not the cause.

`tools/prepare_layout.py` now generates `BARB_SPR_FILE_BYTES` from the complete
packed file. The SFA SD sound offset uses that physical size. Sprite pose offsets
and the logical pose-data length remain unchanged. No source audio, mixer code,
sample length, memory reservation or runtime gain changes are involved. Flash
remains 60,236 bytes, static SRAM 3,576 and SPI reservations 126,028.

## Regression evidence

`build/sound-offset-before/results.json` runs the new bank check on public
build 13. It fails at the first byte. Its entire resident bank hashes exactly as
the wrong ROM slice starting at 155,358, independently confirming the displacement.

Every `tests/check_startup.py` run now reads all 50,609 resident effect bytes from
the emulated SPI chip after actual SD loading and compares them with the selected
bank. This closes the old gap: previous tests decoded correct standalone files
and checked that live audio was non-silent, but did not establish that gameplay
had loaded those files at the correct address.

`--audio-effects` additionally reaches a real game-event call to the linked
`AudioPlay` function, confirms the natural prepare event ID, and varies the sample
ID across all 24 effects and both physical lanes. The actual C producer reads the
resident SPI bank, feeds its FIFO, and the linked interrupt mixer decodes it.
The test captures OCR2A output and requires the entire expected scaled waveform
to appear byte-for-byte, followed by neutral output and an inactive voice.
It checks start/length metadata, decoder restart through repeated lane reuse,
end boundaries and underruns. No replacement bank, audio data or decoder state
is injected. Other voices are muted and gameplay is held in the frontend only
to isolate each effect during capture.

`build/sound-offset-playback-fixed/results.json` passes all 24 effects, totaling
202,436 padded samples, with exact DAC matches and neutral tails. Its
`*-gameplay.wav` files contain the real AVR output rather than host decodes.
`build/sound-offset-native/results.json` also passes music cues and combat load:
50.1 Hz simulation, no raster misses, music underruns or SFX underruns.
The publication validator now requires resident-bank and full playback evidence.

Build 14 release verification also passes all 113 gameplay fixtures, 24 motion
cases, menus, endings, pools/rewind, blade stains, dragging and both SL directions
in `build/release14-final-validated/results.json`. Independent SL fixtures now
reload a real round before injecting controls, avoiding cosmetic state left by
render-only fixtures. The measured stack margin is 178 bytes. Cadence/motion
passes in `build/release14-cadence/results.json`; two consoles agree at all five
settled checkpoints (320 updates) in
`build/network-room/20261027-193605/results.json`.
