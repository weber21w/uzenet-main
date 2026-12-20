# Extended visibility and combat corrections

Wall/decor rendering extends the moving 16x16 cache by four cells on each
side, giving a 24x24 region clipped to map edges. The old DRAW_DISTANCE macro
was not controlling this traversal. The new pass reads rows into unused draw
buffer scratch at byte 512, after the 256-byte map snapshot and 256-byte wall
descriptors; no larger permanent map buffer is allocated.

Actor, item and door collection grows from radius 10 to 14 cells. Enemy AI
activation stays at radius 10, so drawing farther does not activate more distant
enemies. Existing bounded entity lists (32 entries) and the 12-sprite render
queue remain; this reduces range pop-in rather than guaranteeing unlimited
visibility in every crowded scene. Doors use the extended wall bounds.

A conservative plane derived from the nearest pass's minimum wall depth skips
far cells hidden at every screen column. The linked renderer matches the
unculled extended version across 32 saved test views. Far rows and occluded
projected wall columns service the foreground audio rings. Music and SFX remain
preloaded; no asset changes or SD audio streaming are involved.

The chaingun previously fired every five game updates (about 3.8 shots/sec at
19 updates/sec). Single-player now schedules sustained fire from elapsed video
fields, targeting six 70-Hz tics per shot, or 11.67 shots/sec. Slow frames can
deliver more than one hit in an update; sound retriggers still respect the
existing per-update limit. Link games use deterministic two-field increments
per simulation update. Other weapons and enemy AI still use update-based
timing; this is not a complete fixed-time simulation conversion.

Baby difficulty now quarters incoming damage, and dogs use 0–15 damage with
a 180/256 hit chance instead of close-range gun damage. Normal gun damage
remains 0–63 within two cells, 0–31 within four, and 0–15 farther out. These
values and the original weapon cadence come from id Software's
[WL_ACT2.C](https://github.com/id-Software/wolf3d/blob/master/WOLFSRC/WL_ACT2.C)
and [WL_AGENT.C](https://github.com/id-Software/wolf3d/blob/master/WOLFSRC/WL_AGENT.C).
This port still differs in AI timing, movement/visibility hit-chance modifiers
and some boss behavior; it is not claimed to reproduce all original combat.

Validation:

- `Tools/test_gameplay.py` executes extracted production functions for map-edge
  traversal, scratch isolation, damage across all byte values and difficulties,
  dog/gun damage, and chaingun cadence at 10–60 updates/sec, release and empty ammo.
- `WOLF_COMBAT_CHECK=1` verifies actual ammunition consumption over five seconds.
- `WOLF_RANGE_CHECK=1` injects a far-wall scene beyond the old cache, an out-of-range
  wall and a nearer occluder; center depths must be 8, 0 and 31 respectively.
- Existing scanout and audio checks preserve line timing and all 864 mixer cases.

Current ROM: 60,650 flash bytes, 790 free below the bootloader. Static SRAM:
3,554 bytes, leaving 542 for stack. No PAK regeneration is needed.
ROM payload SHA-256:
`7ea7acadeff1656dbd0e06138451de0f3459687bcb87c99e1d7473f2fea266f3`.

All measurements are from the emulator/AVR model, not physical hardware.

The current 24x24 revision averages 44.71 ms for scene plus raster work across
the same 32 saved views, compared with 48.30 ms at 32x32 and 38.38 ms for the
older 16x16 build. This is a four-cell border instead of eight. The 30-second
gameplay check advanced 537 updates (17.9/sec) with no SPI faults or audio
underruns, retained 135 untouched stack-canary bytes, and passed the weapon,
distance and screen-transition fixtures. Chaingun cadence remains 58 shots
in five seconds. The 864 mixer cases and scanout timing checks also passed.
See `build/render-bench/range24.json` and `build/adpcm/game-emulator-checks.json`.

The earlier 32x32 saved-view benchmark averaged 48.30 ms for scene plus raster work,
versus 38.38 ms with the old view window (about 26% more rendering time).
All 32 final output hashes match the uncullled extended renderer. This is a
visibility/performance tradeoff, not a claim of free draw distance.

The earlier 32x32 combined emulator run passed 30 seconds of moving/turning/firing,
all 102 SFX slot/lane cases with overlapping lanes and music, the video/death
transitions, and the synthetic distance fixtures. It measured 58 chaingun
shots in five seconds, zero SPI faults or music/SFX underruns, and 135 untouched
stack-canary bytes. Gameplay advanced 468 updates in 30 seconds (15.6/sec);
this route is not a controlled FPS comparison because combat and movement
change with the new weapon timing. Reports are in `build/adpcm/`.


## Machine-gun cadence follow-up

The machine gun now shares the chaingun's elapsed-video-field accumulator.
Previously it advanced one animation tick per game update and repeated every
six updates, so rendering load directly reduced its firing rate. Sustained
machine-gun fire now takes 72/7 fields per shot (about 5.83 shots/second), versus
36/7 for the chaingun (11.67 shots/second). Both respond immediately to a fresh
press, stop on release, retain fractional time, and stop their catch-up loop
when empty ammunition switches the weapon to the knife. Multiplayer retains
the existing deterministic two-field-per-update timing. Pistol and other
weapon behavior are unchanged.

Production-function tests cover 5 through 60 updates/second, release and empty
ammo, preserving 35 machine-gun and 70 chaingun sustained shots per six seconds
in addition to the initial shot. Audio codec, copy and ISR-timing tests pass.
Current ROM: 61,428 bytes (12 free); static SRAM remains 3,556 bytes.
ROM payload SHA-256:
`b94f8f5e0cb6882998c2ad88a5c2fc17a4c0b02348dd8cc383a1c3d30c92c1f0`.
The existing PAK v4 is unchanged.
Emulator verification measured 29 machine-gun shots and 58 chaingun shots in
five seconds. Gameplay and firing checks completed with zero SPI faults and
zero audio underruns. Hardware has not been tested.

## Blinking crosshair

Gameplay now draws the existing tiny plus glyph centered at (64,32), toggled
by bit 3 of the gameplay frame counter. The mark is three pixels wide and
three tall within the existing 3x5 glyph cell. Menus and the dedicated automap
do not call this HUD path. No assets or static SRAM were added.

To fit the flash limit, the automatic-gun helper now uses its existing shooting
flag to detect ammo exhaustion instead of preserving a duplicate weapon-type
snapshot. Both production shooting and the test fixture clear that flag on
knife fallback. Cadence/release/empty-ammo tests pass; emulator firing remains
29 machine-gun and 58 chaingun shots per five seconds. The two blink phases
were checked in the framebuffer, with no SPI faults or audio underruns.
Build: 61,416 bytes flash (24 free), 3,556 bytes static SRAM. Existing PAK v4
is unchanged. ROM payload SHA-256:
`cc687c14bbab7b2bdf1cf018d9dfdfb8ab7b6005e72c4cce6a1bdac7a245a320`.
