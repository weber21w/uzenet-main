# Iteration 33: queued inline-mixer sound effects

The game now enables a compact stock Uzebox sound-effects set by default.

## Sounds

- cue strike, scaled by selected shot power
- ball-to-ball collision, scaled by impact speed
- cushion collision, scaled and attenuated relative to ball impacts
- pocket drop
- menu/selection confirmation
- foul
- rack win/loss result

## Collision coalescing

A break may produce many ball and cushion contacts in one 60 Hz update,
especially when adaptive two-step physics is active. Calling `TriggerFx()` for
every contact makes the same patch restart repeatedly and can obscure the
important events.

The audio layer therefore keeps the loudest ball impact and loudest rail impact
for the frame, plus one priority event. `PoolAudio_Flush()` submits no more than
three effects per frame. Pocket, foul, and win sounds supersede lower-priority
cue/menu events.

## Mixer profile

The default build uses the four-channel inline mixer:

```text
SOUND_MIXER=1
SOUND_CHANNEL_5_ENABLE=0
```

It uses three wavetable channels plus the noise channel and does not allocate
the VSync mix buffer. PCM is not needed by the current effects. Tremolo, pitch
slide, patch loops, and channel expression are compiled out because none of the
seven small patches uses them.

Build normally with audio:

```sh
make clean && make safe
make balanced
```

For a diagnostic build with game audio disabled:

```sh
make silent
```
