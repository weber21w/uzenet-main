# Pass 15 - Music and sound effects

Pass 15 adds an original compact soundtrack and event SFX without touching the
custom scanline renderer or adding per-frame SPI traffic.

## Build configuration

```make
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_INLINE -DSOUND_CHANNEL_5_ENABLE=0
KERNEL_OPTIONS += -DMUSIC_ENGINE=STREAM -DSTREAM_MUSIC_RAM=0
KERNEL_OPTIONS += -DNO_PC_TREMOLO=1 -DNO_PC_SLIDE=1 -DNO_PC_LOOP=1
KERNEL_OPTIONS += -DNO_CHAN_EXPRESSION=1
```

`audio.c` owns the flash patch table, three looping STREAM songs, and the audio
mode/scene state. Gameplay only emits discrete event calls; it does no sample
mixing and performs no audio file reads.

## Music layout

Channel 0 is always the lead melody. A second wave channel supplies light
bass/harmony and can be stolen by SFX. Channel 3 is reserved for noise effects.
Gameplay alternates between two themes; title and level select share a menu theme.

## Sound effects

UI navigation, skill select/assignment, rescue, explosions, water/fire deaths,
win/fail, and pause have dedicated short patch-command effects.

## Audio menu

The pause menu adds `AUDIO`:

- BOTH
- SFX
- OFF

The mode is intentionally not persistent yet.
