# Custom rhythm-wave storage and audition

The alternate melody family uses exclusive wave page 18 (patches 32/43..46),
and its bass uses exclusive page 19 (patch 33). Both are already fitted from
the original SPC instruments. The rhythm/harmony part, patch 42, shares page
16 with the regular battle guitar, patch 30. Changing page 16 globally would
therefore change that other arrangement too.

The tightest arena, MAP2, uses 61,134 of 61,440 application bytes: 306 free.
Another full 256-byte wave would consume most of that headroom. A replacement
wave uses no additional space. Page 20 belongs to the winner/result song,
which runs in the separate frontend overlay; it is unused during arena play.
That arena slot can hold a separate rhythm wave while the frontend retains
its original winner wave. Page 21 is deliberately left alone: local pause/QUIT
can briefly arm the setup song before the frontend handoff.

Two private MAP2 prototypes demonstrate this reuse. They replace arena page
20 and change both patch 42's PC_WAVE command and its fixed-wave metadata to
20. This covers all rhythm voices, including the fixed fifth voice. Inner UZE
CRC32, changed-page CRC16 entries and descriptor CRC16 are recomputed. Only
pages 24, 58 and 137 differ from the released arena image. The protected prefix,
lead/bass pages, program footprint and padded UZE size are unchanged.

The rounder and clearer variants adjust the existing guitar's harmonic
balance. Their wave RMS matches the baseline within 0.01 dB. Actual AVR captures
of normal and fast music pass without clipping and verify the loaded image and
embedded music cache. These are auditions rather than a production waveform
change: public build 12 retains its approved wave bank.

`build/midi-custom-wave/current-rounder-clearer-native.wav` plays current,
rounder, then clearer for about 12 seconds each, with half-second gaps. Levels
are not normalized. All three segments come from ROM execution and OCR2A
register capture in the AVR emulator, not the offline synth model.

Candidate waves, private single-UZE prototypes, raw DAC traces and storage
proofs are under `build/midi-custom-wave/`. They are not public downloads or
replacement deployment instructions. The normal release still requires only
its one padded UZE with concatenated assets through packrom `dependency=`.
