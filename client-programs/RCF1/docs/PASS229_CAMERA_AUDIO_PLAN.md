# Pass 229 — camera modes and engine audio plan

## Camera

SELECT cycles three positions:

1. **Normal look-ahead** — default; keeps the Pass226 lead settings.
2. **Far look-ahead** — aims at a farther racing-line point and allows up to 80
   px horizontal / 64 px vertical lead, leaving at least 32 px of rear view.
3. **Centered** — eases the lead back to zero.

The cycle is edge-triggered, so holding SELECT does not skip through modes.
Both look-ahead modes retain the existing 1/8-per-frame smoothing.

## Player SFX priority

The current game only calls `M18AudioTriggerSfx()` for player-car skid and hard
impact events. AI cars do not emit SFX. Short skid sounds wait while the SFX
stream is busy; a hard player impact intentionally replaces the current effect.
The player therefore already has priority over all car-generated SFX.

The mixer currently has one music stream and one SFX stream. A continuously
looping motor sound placed in the SFX stream would occupy it and suppress player
skid sounds. Keep that lane for player effects; engine audio needs a separate
voice or a deliberate engine-duck/pause-and-resume policy.

## Electric motor sound recommendation

The archive contains music and two skid effects, but no engine sample. A handful
of speed/RPM layers is a better first target than dozens of closely spaced
samples: low, middle, and high sustained loops, plus optionally a short
acceleration transient. Switch bands with hysteresis so speed fluctuations do
not chatter between samples. Each loop needs a clean seam and similar level;
interpolate or crossfade only if a future audio path supports it.

Candidate sources to audition before importing:

- Freesound's [SFX-motor-loop-001](https://freesound.org/people/henrikcederblad/sounds/456324/) is described as a motorized toy sound, 4.52 seconds, mono WAV, CC0.
- OpenGameArt's [Motor Sound Effect](https://opengameart.org/content/motor-sound-effect) is a CC0 loop candidate, but its author describes it as made with their mouth.

Neither has been included yet. Listening against the game is needed to choose a
usable timbre. The audio path currently runs the title music plus one SFX stream;
adding another continuous motor voice would need its own mixer work and timing
verification.
