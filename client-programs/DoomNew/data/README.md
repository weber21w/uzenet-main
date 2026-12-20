# Local build inputs

The default build requires `e1m1.flac` through `e1m5.flac` in this directory
and the following WAV files, with these exact filenames:

```text
ssg.wav
ssg-open.wav
ssg-load.wav
ssg-close.wav
pistol.wav
rocket launch.wav
explode.wav
plasma.wav
item.wav
door-open.wav
pain.wav
death1.wav
door-close.wav
teleport.wav
death2.wav
weapon-pickup.wav
switch-on.wav
switch-off.wav
platform-start.wav
platform-stop.wav
player-umf.wav
jump.wav
```

FFmpeg converts the recordings to mono PCM at 15,180 Hz before encoding.
`tools/build_doom_adpcm.py` generates packed audio, decoder previews, metadata,
and the C asset header under `audio/generated/`.

`doom_*_support.bin` files are generated collision and navigation data used
with the map headers in `maps/`. These are source build dependencies and are
included in the source tree. WAV and FLAC recordings are excluded from Git.
