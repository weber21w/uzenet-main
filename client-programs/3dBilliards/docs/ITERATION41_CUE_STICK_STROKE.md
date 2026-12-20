# Iteration 41 — visible cue stick and stroke animation

This iteration adds a hardware-rendered cue stick and a short pre-shot stroke
without changing the fixed-point ball simulation.

## Rendering

- 16 directed cue-tip frames at 22.5-degree increments.
- 8 undirected shaft frames shared across opposite directions.
- Existing Mode 13 palette entries are reused for wood, shadow, ferrule, and chalk.
- Balanced profiles draw two 8x8 cue segments.
- Four-overlay safe profiles draw the tip segment only so the ghost ball and aim
  guide still retain overlay capacity.
- The cue is a normal overlay during aiming and becomes critical during the
  strike frames so it is not dropped by RAM-tile admission at contact.

The generated asset is 24 tiles / 768 bytes when enabled. It is compiled out
with `CUE_STICK=0`.

## Stroke

Pressing Y now starts a seven-frame stroke:

1. the cue rests at a power-dependent distance;
2. it pulls back two additional pixels;
3. it advances to cue-ball contact;
4. the existing shot physics and cue SFX start on the following frame.

The shot animation is pause-safe and uses one persistent byte. The opening rack
remains the static ROM background during a pre-break stroke, then switches to
moving ball sprites on the physics frame.

## Builds

```sh
make safe
make balanced
make nocue       # flash fallback; restores immediate shot firing
```

## Validation

- `tools/test_iter41_cue.c` checks pullback/advance ordering, pause handling,
  and static-rack transitions.
- `tools/gen_cue_stick_tiles.py --check` verifies the generated tile include.
- `tools/render_mode13_previews.py` emits `strike_actual_mode13.png` from the
  real palette, VRAM, sprite banks, and descriptors.
