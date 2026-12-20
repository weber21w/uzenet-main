# Pass 231 — procedural motor audio

## Sound design

Instead of relying on a field recording with clunks or track noise, this pass
generates three one-second, loopable unsigned 8-bit motor tones at the audio
source rate. Each is a square wave with a soft amount of overtone, small phase
wobble, and periodic commutator-like tremolo. The loop lengths contain integer
cycles, so the source seam is exact. The three fundamentals are 126, 189, and
252 Hz. Their peak stays modest, and the engine is mixed at volume 48/255.

Preview the decoded loops at the actual in-game engine volume (48/255):

- `audio/engine-low_game_preview.wav`
- `audio/engine-medium_game_preview.wav`
- `audio/engine-high_game_preview.wav`

The louder `*_2bit_preview.wav` files are useful for inspecting the encoded
waveform before the engine voice volume is applied.

The reproducible generator is `tools/synthesize_motor_loops.py`. `make audio`
generates the raw tiers, packs them with the title music and player skid
effects, and writes the volume-adjusted previews. The motor is synthesized,
not a recording; the external candidate
downloaded while investigating alternatives is not included in the game.

## Speed selection and priority

Player speed controls the desired tier. The tier mapper has separate upshift and
downshift thresholds, preventing speed jitter near a boundary from switching
back and forth. The requested change takes effect at the current loop boundary.

The engine uses the existing SFX voice at low volume. Skid and impact SFX replace
it at full SFX volume; after an effect ends, foreground service restarts the
engine loop at the latest requested tier. AI cars still produce no engine or
collision sounds. This adds no third audio voice and does not modify the
scanline mixer or video mode.

## Validation

The audio package now contains five SFX records: short skid, hard impact, then
the three engine tiers. Decoded music plus the maximum decoded SFX peak plus the
existing startup offset remains below the mixer clipping limit. The generated
tiers are one second each and the package remains within the SPI RAM budget.

No AVR compiler is installed in this environment, so an AVR build and the
standard `avr-size -C --mcu=atmega644` report could not be produced here.
