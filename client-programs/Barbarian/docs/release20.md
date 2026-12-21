# Development build 20

This release collects the AVR assembly and scheduling optimizations since
build 19: packed-pixel composition, row/history preparation, frame dispatch,
coordinate projection and smoothing, SID synthesis/refill, SD admission and
dedicated graphics SPI transfers. Original gameplay and the packed graphics,
effects and music banks remain unchanged. All title, Back/Quit, scrolling,
blood, sword, goblin, boss and ending features from build 19 remain present.

Graphics writes now use 17 clocks per byte; reads retain their 18-clock cadence.
The graphics raster guard and generic audio transfers retain their contracts.
The exact published ROM's native gameplay/audio/menu, two-console rollback,
scanout, graphics timing and stress reports are included in the source archive
under `release-validation/build20`. Measurements and limitations are recorded
in `summary.json` and the included reports.

Flash uses 61,372 / 61,440 bytes and static SRAM uses 3,601 / 4,096. SPI RAM
reservations remain 130,928 / 131,072 bytes, leaving 144 bytes across gaps.
Simulation remains nominally 50 Hz. Consistent 50 fresh draws per second,
physical hardware/card verification and a full natural campaign are unfinished.
Controlled rollback checks do not establish Internet loss/jitter tolerance;
intermittent connection-ticket timeouts are not claimed resolved.

The ROM target and runtime asset loader now use `BARBARIN.UZE`.
Save `BARBARIN.UZE` in the SD root; 128 KiB SPI RAM is required. Both online
players must use the same ROM. B is fire/confirm, Y is back and the offline
decapitation test shortcut, Start opens Back/Quit, and Start+Select joins/leaves
UzeNet.

[ROM](https://uzenet.us/api/roms/29/download) ·
[Source](https://uzenet.us/try/barbarian-source-build20.zip)

ROM SHA256: `f4fb01cf3ab8380acf66a976ab89c0b407f3743b03b9840b7c4a56d351cb610b`.
