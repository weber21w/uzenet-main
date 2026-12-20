# Pass 230 — human-paced AI and motor-audio source

## AI steering

The previous personalities revised steering every 1–3 frames (roughly 20–30
updates per second). Difficulty now controls how often the AI re-evaluates its
steering. Between decisions it holds the current correction, like a human
holding a direction for several frames, and uses a small hysteresis band to
avoid toggling around the target slip. Easy decisions land around 4.5–5 Hz,
Normal around 6 Hz, and Hard around 7.5–8.5 Hz, depending on personality.

Easy also reduces corner pace, top speed, and rubber-band strength, widens the
steering dead band, and makes mistakes more likely and longer. Normal is near
full pace. Hard uses full pace and the weakest mistake settings. The existing
steady/hothead/smooth personalities still influence each car within the chosen
difficulty.

Press A to cycle Easy → Normal → Hard. Easy is active at startup. AI difficulty
is shared by all three opponents and can be changed during a race.

## Player SFX

The SFX stream remains player-only. Short skid effects wait until it is free;
hard impacts replace the current player effect. The AI still emits no SFX.

## Electric motor sample

The previous suggested sample was a poor match. A closer source is JeroenWals's
[Freesound Toy Car pack](https://freesound.org/people/JeroenWals/packs/33263/):

- [electrische auto sloom.wav](https://freesound.org/people/JeroenWals/sounds/592496/) — described as a slow, soft spinning electric toy motor; 6.333 s, 44.1 kHz, stereo, CC0.
- [electrische auto lang.wav](https://freesound.org/people/JeroenWals/sounds/592497/) — described as a long spinning electric toy motor; 35.5 s, 44.1 kHz, stereo, CC0.

These are motor-only recordings, avoiding the tire and track noise in normal RC
car drive-bys. They have not been auditioned or imported yet. The pack calls
them short/long/slow recordings, not calibrated RPM tiers, so listen first and
choose stable loop regions before deriving low/medium/high layers.

The current scanline audio mixer has one music stream and one SFX stream. A
continuous motor loop on the SFX stream would mask or replace player effects.
Keep player SFX priority and add motor playback only with a separate engine
voice or a carefully tested duck-and-resume scheme. That mixer change is outside
this pass.

## Validation and scope

The AI host simulator can take an optional fourth argument for difficulty
(0=Easy, 1=Normal, 2=Hard). A 120-second host run was used to check all three
levels: all cars completed laps without repeated recovery on Normal and Hard;
Easy was substantially slower and more error-prone. No video mode, raster, or
scanline source changed.
