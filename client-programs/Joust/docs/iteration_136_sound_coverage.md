# Iteration 136: missing sound coverage

Local v1 development build 8 fills three previously silent sound mappings:
invulnerability (0A), platform dissolution (0E), and CheepCheep (11). The last
has no known gameplay trigger; no new trigger was invented.

Used arcade samples are preserved byte-for-byte. Unused catalog entries 3, 8,
and 13 now contain captures made by running the original Joust 7800 ROM in
ProSystem libretro, revision 8a88014287c7a01cd568067e5a557d0a2b2a051f.
The capture script saves source/core hashes and sound-driver traces. It checks
that both channels have ended and output is silent before starting each ID.

Catalog version 2 prevents an old pack being accepted with the new mapping.
The original version 1 pack remains in audio-preview for reproduction of
earlier builds. Normal make uses audio-complete and copies the matching SFX
beside default/JOUST78.UZE. AUDIO_PACK can override this path.

## Verification

- Native AVR GCC 7.3 build: 61,418 flash bytes, 49 RAM tiles, 244 bytes stack.
- Pack: 129,750 bytes, 1,322 SPI RAM bytes spare; no PCM clipping before ADPCM.
- Actual ROM emulator: exact SD-to-SPI copy, two simultaneous voices, each new
  supplemental sample starts and reaches its end, 48-byte stack guard intact.
- No-BL5 startup: notice displayed, title reached, silent gameplay starts.
- Maximum measured line deviation: two cycles, with and without sound.

Evidence: default/native-audio8/audio-verification/result.json.

## Remaining audio differences

The ROM's skid pitch stream loops every 32 sound service ticks, but our
finite arcade crop and scheduler do not implement continuous skid. A seamless
loop requires decoder/cursor work within the cycle-counted ISR; this iteration
does not change that ISR. Player birth and invulnerability end normally in the
original streams (they are not chained or infinite). Existing arcade aliases
and hardware listening comparisons remain open. Rendering, high-score and
broader original-game parity work is not changed by this iteration.

This build is local; uzenet.us remains on build 7.
