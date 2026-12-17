# ArduBaseball for Uzebox

An arcade baseball game built from the shared Uzebox front end of ArduHockey
and ArduSoccer. James Howard's original player art is adapted with a baseball
diamond, bat, ball and new sampled bat/glove effects. ArduHockey is complete
and remains unchanged; all baseball work is isolated in this project.

The display retains the 136x80 four-colour scrolling view, separate 224x7
ROM-tile HUD, and 60Hz checkerboard field overview. Gameplay targets 30 FPS.
The 256x256 field has nine defenders, a batter and up to four moving runners.
The camera follows ground position and fly-ball height.

## Play

Matches default to three innings. Options offer 3/5/7/9 innings, difficulty,
power swings, fielding assistance, team names, sound and solid/blended radar.
The visitor/white team bats first; red/home bats second. Three outs switch
sides. Regulation ties remain draws; no overtime or shootout is borrowed from
hockey. A leading home side skips an unnecessary final half-inning, and a
walk-off ends the game.

The duel between pitcher and batter has its own close view from behind the
plate; contact cuts to the field. docs/batting-view.md explains the design.

- Pitching: D-pad moves the target. Hold B (fastball), X (curve) or Y
  (changeup) to wind up and release to throw. The meter's marked band is the
  fastest; past it the pitch goes wild. Left/Right bends a curve early in flight.
- Batting: D-pad moves the bat mark over the pitch. B swings, X swings for
  power, Y squares to bunt. The bat takes a moment to arrive, so swing just
  before the ball does; A in that moment holds up. Early pulls left, late goes
  right. Meeting the ball low in the mark hits it along the ground, high in the
  mark lifts it. Power has a smaller mark and less time.
- Running: hold A to advance; B returns a non-forced runner still between
  bases. Forced runners advance automatically. Release A to hold at a base.
- Fielding: D-pad moves the selected defender; R switches to the nearest
  available fielder. A throws to first, X second, Y third, B home. Other
  fielders provide automatic support; field-assist controls idle human fielders.
- Start pauses/resumes for everyone. Start+Select exits locally.
- Results: L/R statistics, B rematch vote, X swap teams, A menu.

NORMAL and HARD change the computer opponent in solo play: its swing timing,
pitch speed and location, and fielding. Matches between people have no computer
side, so the setting has no effect there. NORMAL solo games also show the batter
where the pitch is heading once it is halfway in.

Solo AI, two local controllers, two UzeLink consoles and four-console Uzenet
are supported by the inherited confirmed-input transport. In four-player games,
each team has two human seats: the batter alternates each plate appearance,
with the partner managing runners. On defense, one teammate pitches and both
can control separate fielders. Field numbers identify the controlled defenders;
the ready prompt shows BAT/PIT seats (C means computer).

Four balls award a forced walk; three strikes retire the batter. Fouls preserve
the plate appearance and cannot produce a third strike except on a bunt.
Fair contact becomes a live ground/fly ball. Catches retire the batter; existing
runners automatically return to tag up, then may advance. The defense can make
force outs and tags, including multiple outs during one live play. Removing a
trailing force removes the forces ahead. Runs are canceled on a third force
out or batter retirement before first. Airborne balls over the fair fence are
home runs; ground balls across it award two bases. Awards restore the play's
starting score before assigning runs, so already-moving runners cannot score
twice. Inactive plays settle after the ball is held and runners stop.

This first version uses assisted tag-up and base reception: throws arriving at
a base select its covering receiver. It does not model steals, pickoffs,
pitcher fatigue, substitutions, hit-by-pitch, errors, appeals, infield-fly calls,
extra innings or official hit/RBI scoring. Statistics report fair contacts,
safe reaches, walks, strikeouts and runs. Scores cap at 99; counters saturate
at 255. A long unresolved play settles after 20 seconds.

## Build and deployment

`make` uses the adjacent Uzebox kernel and dependency-capable packrom. Copy
**only dist/ArduBaseball.uze** to SD. All consoles need the same build. The
single padded 60KiB application contains every runtime asset and its appended
16-byte manifest; no separate SD data or SPI RAM is required.

Baseball has independent identity ARDUBAS1, build 2, UzeLink barrier 0x4201,
and EEPROM ID 0x4242. It cannot join hockey/soccer online sessions or overwrite
their saved preferences. Online requires UART-v4 INPUT_STREAM v1 at 57600 baud.
Build 2 (the close-up duel) is published in the uzenet.us game library and web emulator, and under
client-programs/ArduBaseball in https://github.com/weber21w/uzenet-main. That copy
vendors the exact kernel and packrom sources, so plain `make` there is standalone.

Two flash-streaming 2-bit ADPCM voices provide bat cracks, throws, glove thuds,
umpire cues, scoring fanfares and the original recorded crowd. Sounds are
created offline, with no runtime synthesizer or PCM buffer. Crowd Cheer by
FoolBoyMedia is CC0; see NOTICE.md and data/audio/README.md for attribution.

Baseball gameplay lives in Baseball/. Soccer/ retains common types, the engine
front end, fonts and original reference material; uncompiled hockey/soccer
sources and fixtures are historical references, not additional game modes.
Supported checks: make test; tests/test_baseball.py; tests/test_features.py;
tests/test_audio.py; tests/test_games.py
(whole-game simulation on the build machine); tests/test_soak.py (long AVR play);
tests/emulator_smoke.py; tests/play_cuzebox.py (a full solo game in headless
CUzeBoxEX); tests/test_online.py, optionally --stress. Native checks require CUzeBox; online checks need Uzenet sources,
OpenSSL and temporary localhost sockets. verification/ contains measured results.

Current validation: 57,094/61,440 application bytes (4,346 free),
3,789 static SRAM bytes, and 195 bytes minimum observed stack margin.
All 71 native baseball scenarios, 102 UI layouts, whole-game simulations,
audio/raster/cable checks and four-console normal/dense localhost matches
passed. Five minutes of busy solo play held every update to two display fields.
Physical hardware and public-WAN play remain to be tested.
