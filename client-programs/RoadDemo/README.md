# RoadDemo

A pseudo 3D road for the Uzebox, after Mot's PICO-8 tutorial
"Creating a pseudo 3D racer" (parts 1 to 3: corners as skewed segments,
a smoothly turning camera, roadside objects drawn back to front, and hills).

A four lap race against three computer cars, or against another player
on Uzenet (two players and two computer cars).

Menu: B races the computer, A looks for an Uzenet player; either way the
car is set up first (Up/Down and Left/Right, B to go on, Start or Y back).
In the race hold B or Up to accelerate, Left/Right to steer; with the manual
gearbox SR changes up and SL down. Start goes back to the menu (online:
press it twice to leave).

* The cars are built on RCF1's handling (`car.c`, ported from its
  `car_physics.c` and `rcp_contact.c`): acceleration, the steering ramp,
  powerslides, kerbs, grass, the barriers, and car to car contact. Hills slow
  a car going up and speed it up going down.
* Car setup (build 13): 6 points to spend on grip, acceleration and top
  speed, 0 to 4 on each; 2 on each is the car the computer drives. Grip is
  how much a corner pushes the car out, how fast slides die away and how
  much speed the tyres scrub off in corners. What a level is worth was
  tuned with `tests/setups.sh`: an ideal driver's laps with 16 ways of
  spending the points are within 1.1 to 2.9% of each other, depending on how
  hard it drives.
* Gearbox (build 13): automatic, or manual. A manual gear pulls 1/4 harder
  than the automatic in the upper half of its range, half as hard when the
  car is too slow for it, and holds the car back past its top (the rev bar
  blinks). It also has a level more
  acceleration and top speed than the points bought (a fifth box on the setup
  screen), to be worth the work: changed well it gains 0.25 to 0.65 s a lap.
  The strip shows `M` and the gear.
* Slipstream (build 13): within 9 segments behind another car and in line
  with it, a car gains up to 6 speed units (28 km/h) of top speed, over 0.8
  s, and loses it as slowly, so there is time to pull out and pass. The strip
  shows a mark after the speed. The computer drivers use it too.
* Start (build 13): the lights go out after a wait that differs each race
  (20 to 83 frames after the last lamp, from the race's seed). The strip
  shows the reaction time. Throttle held as they go out, or within 5 frames,
  is a jump start: the car waits 1.25 s.
* Records (build 13): the best lap and race, and the last setup, are kept in
  the EEPROM (kernel block `0x5244`), written a byte a picture so nothing
  stops. The menu shows them.
* Between RCF1's 16 speed steps the cars' motion is now interpolated (build
  13), or a few units of speed would do nothing. Everyone laps a little
  faster for it.
* Signs and bushes are solid (build 8): they stand on the grass, and a car
  that runs into one stops dead and is pushed toward the road (build 10) (`obj_hit` in `car.c`; `road_obj()` in `RoadDemo.c` says where each is,
  from the same table the drawing uses). A sign is solid at its post, a bush
  across its width; both stand well clear of the kerb (1.5 and 2
  units out, the barrier is 2.5), so only running wide onto the grass
  hits them. Trees stand behind the barrier. The computer drivers
  aim well ahead and so cut across a corner's inside; off the road they aim
  just 2 segments ahead, back on before the bushes (now and then one still
  hits one, as a person might).
* Retuned for a view from behind (builds 4 and 5): RCF1's long slides and
  tight corners suit its top-down view, but here they were too hard to hold.
  The top speed is 64 instead of 79, slides die away 6 times faster and go
  half as wide (`CAR_TOP`, `SLIP_GRIP`, `SLIP_SHIFT` in `car.h`). A corner
  no longer turns the car's angle to the road on its own: it pushes the car
  toward the outside, more the faster it goes, and the player steers into it
  to hold the line.
* Self-centring (build 5, a quarter quicker since build 8): with Left and
  Right let go the car turns back to face down the road, faster the faster
  it goes (`CENTER` in `car.h`).
* The circuit (`TRACK` in `tools/make_data.py`) has corners eased in and
  out, 8 units in radius or more but for one uphill hairpin, and straights
  of 12 segments or more between them. A tunnel runs through the hill
  after the right-hander before the back straight, 22 segments long and
  curving right inside (`TUNNEL` corners in `TRACK`). Its walls stand where
  the barriers always are, so the cars' physics do not change.
* The road is 6 units wide, but wider in two places (`WIDE` in
  `tools/make_data.py`, build 8): 8 units on the start and finish straight,
  and 9 from the back straight through the hairpin, for room to pass. It
  widens and narrows over 8 segments. The width per segment (`road_hw` in
  `data/track.inc`) sets where the road, kerb, grass and barrier are for the
  physics (`car.c`), how much room the computer drivers think they have
  (`ai.c`), and how far out the racing line goes.
* The computer drivers (`ai.c`, from RCF1's `rcp_ai.c`) steer and brake with
  pad inputs along a racing line made by `tools/make_data.py`, with
  personalities, mistakes, passing and catching up.
* The view always looks down the road from behind the player's car. Every
  car is drawn at its heading relative to the road, one of 32 rotations
  rendered from a box model of a simple open-wheel (F1) car: tyres, nose,
  sidepods, helmet and wings, with thin boxes for the suspension arms. Slides
  and spins show. The two placeholder body colours are swapped for each
  car's own while drawing (`rows.S`).
* The HUD is a text strip across the top: place, lap, the lap time, speed
  in km/h, engine RPM with a 4 step rev bar, and the gear. The minimap below
  it shows the circuit and every car.
* Lap times (build 9): the race keeps a clock from GO and each car's lap
  start and best lap, in the race step itself, so both consoles agree online.
  As a lap ends the strip holds its time for 3 seconds (blinking if it is a
  new best); the first lap counts from GO. Over the line the banner shows
  the place and whole race time, then the best lap and how to leave, in
  turn.
* Crashes (build 9): a hard hit (a sign, a bush, the barrier head on) or a
  firm knock from another car shakes the camera side to side, dying away
  over half a second, with a low rumble of slow noise while the engine
  quietens. Only the player's own contacts are felt.
* Rumble (build 9): the game sends the UzeBus haptic byte `0b01iiiMm0`
  (bus id 0) down the first pad port from the vsync callback, after the
  kernel has read the pads: both motors for a hard crash, the large one while
  the shake dies away, the small one while a wheel is on the kerb or grass at
  speed, off otherwise. It is sent when that changes and again every half
  second while a motor is on. The start condition goes from latch up and
  clock down straight to clock up and latch down in one port write, and a
  write with both lines down ends the session, as CUzeBox's decoder wants.
  An ordinary pad ignores it; in CUzeBox, enable haptics on the pad's
  virtual device to feel it on a host gamepad. Rumble is local only and is
  not part of the online lockstep.

## Uzenet

`network/roaddemo_net.inc` uses the Uzenet v4 UART client
(`network/vendor`, the same as FireFighter's) in lockstep: each console
runs the whole race, all four cars, and they only send their pads. A step
is 4 frames; each sample carries the 3 inputs read on each of its frames
(2 bytes, with redundancy, 1 step of input delay). The physics and the
drivers are integer code that depends only on the inputs and the Room's
seed, so both consoles see the same race.

Only consoles whose race runs the same may meet: `NET_VERSION` there goes up
to the build number whenever the race step, the physics, the drivers or the
track change (build 12 on; builds 3 to 11 all said 1, so different builds could
be matched and drift apart). When a player leaves, both consoles stay
connected for a second first: the Room closes with the first to hang up, and
the other could be left waiting 15 seconds for the last step (build 12).

Each player's setup goes in place of the inputs in the countdown's first 100
frames, when they do nothing, and both consoles take the two setups at frame
60. Gear changes use two spare bits of a sample (build 13).

RCF1 sends each car's state instead (snapshots), but the Uzenet module only
opens snapshot streams for RCF1's own game ID, so this uses pad lockstep,
which works for any game. The sound mixer services the UART on every line
(`tools/prepare_network_mixer.py` makes the copy that pauses the ESP while
the receive ring is full), which costs about 28 cycles a line.

## How it draws

There is no frame buffer: 240x88 pixels would not fit in 4 KB of RAM.
`videoMode/` is a custom video mode that draws each row as a list of runs of
one colour, so a row costs a few cycles per run instead of per pixel.

* The text strip (build 8): the top 7 rows (14 scanlines) gave way to 7
  scanlines of 40 characters of 6 by 7 pixels, drawn like mode 1's tiles
  from `strip_text[]` and a font made by `tools/make_data.py`, each glyph in
  its own colours. The other 7 lines are not drawn at all, so their time
  goes to the game, and the text costs nothing to build. Both changes are
  worth about 12% more frames than the HUD drawn as runs. Rows are still
  numbered from 0; the first shown is `SPAN_ROW0` (7).
* Every run takes exactly 6 clocks a pixel (build 8 fixed a clock too many
  per run, which shifted later runs right and made busy lines too long).

* Each frame the game builds every row as two run lists, the base (sky and
  hills, or grass, rumble strips, road and lane marks) and an overlay (the
  objects and the car, painted back to front), then merges them into the
  mode's format (`rows.S`).
* `span_rows[]` points at each row. New rows are written into a ring buffer
  just ahead of the oldest row still on screen, so the picture always shows
  complete rows, even though a build takes two frames.
* The picture rate is fixed at 30 a second (build 8): each picture is
  built, then the game waits for the second frame since the last one, and
  steps the race twice. The pads are read at every vsync (a post vsync
  callback), so each of the two steps gets its own frame's buttons: the
  race and the controls both run at 60 Hz.
* Start lights (build 11): during the countdown a gantry of five lamps
  stands over the road; one lights every 24 steps from the 60th, each with
  a 440 Hz beep, and all go out, with an 880 Hz beep, on the step the race
  starts (`go_at` in `sim_frame`), then GO. The gantry is written into
  the overlay as one stretch of 12 runs (`lights_row`), which leaves room
  for the minimap beside it.
* Race sounds (build 11): the tyres squeal on the road when the car slides
  (|slip| 8 or more, above about 150 km/h), on the engine's octave channel at
  about 1.1 kHz with a warble, louder the more it slides; sliding on the
  grass is gravel noise as before. On an upshift the revs fall at once and
  the engine quietens for 6 frames, as the throttle lifts; a downshift
  blips the revs up. `tests/start.py` takes the lights' pictures and writes
  `start.wav`.
* The nearest other car's engine (build 10) plays on the third wave
  channel, within 24 segments: its pitch from its own speed (the same gears
  as the player's), its volume falling away as the square of the distance,
  and a Doppler shift by the closing speed along the road, f * 264 / (264 -
  closing) (sound is about 264 speed units), glided over a few frames: it
  rises as a car comes up behind and drops as it goes by. `tests/doppler.py`
  parks the player at the roadside and writes `passby.wav`. Only heard: the
  race does not see it.
* Signs and bushes push back (build 10): hitting one still stops the car,
  and also pushes it sideways toward the road, harder the faster it hit,
  even a slow one. While that push lasts, a move toward the road is not
  stopped by them, so a car caught between them and the barrier gets back
  out (`tests/stuck.py`: build 9 stayed there).
* The barrier never stops a car moving back toward the road (build 12).
  Where the road narrows it could close in over a slow car, which then stayed
  there. `tests/escape.sh` compiles the physics for the PC and looks for
  places a car cannot leave, from 233280 starts.
* Depth (build 10), all cheap in this video mode:
  * Shadows: each of the 32 car frames is rendered (`tools/make_data.py`)
    over its own shadow, the car's outline on the ground turned with it and
    a little nearer the camera. No extra sprites or time beyond a few runs.
  * Camera pitch: the horizon (`hor16`, in sixteenths of a row) dips as the
    car speeds up and rises under braking, jolts on the kerbs and grass and
    jumps in a crash. Everything projected moves with it, the hills too
    (more sky above them). Only shown: the race does not see it.
  * Parallax: the near hills are their own layer, a shape every 64 pixels
    (`near_hills`, a start and length a row), scrolled at the turn rate; the
    mountains behind them go half as fast. The hills' rows are built
    straight into the base runs, so a tunnel mouth clips them as usual.
  * Haze: grass, road and kerbs fade toward the sky's colour in two steps by
    how wide the road is drawn (about 10 and 18 units away), and the ground
    beyond the road's end is the farthest shade. Near rows skip the lookup.
  * Code that is not hot (the camera, the text strip's layout, sound, the
    pads, setup) is built for size (`SMALL`); the game is otherwise -O3.
    That saved about 3 KB. Number formatting stays -O3: built for size it
    divides by library call, 6000 cycles a picture.
* Hills: each corner has a pitch that eases into the next corner's, and the
  road's height is skewed like its turns, so the camera follows the road.
  Rows are only filled above what is already drawn, so a crest hides the
  road behind it, and each object is cut off at the crest in front of it.
* The tunnel: in its rows the grass becomes a verge and walls, and its
  ceiling is filled from the top down like the road from the bottom up,
  with a lamp every 4 segments; the walls and the road under each lamp are
  lit (build 10). The walls are drawn in bands, lit and dark, that stand up
  the screen: the walk down the road records where each band
  ends on each side (the nearest wall hides what is behind it round a bend),
  and every tunnel row puts the bands outside its own walls. Each mouth is a
  window: rows where it is only show what is beyond it between its sides;
  outside is the hillside and concrete frame of the way in, or the walls
  round the way out. Objects past a mouth are not drawn. Seen from far off the
  dark far end starts at the mouth's top (build 13; before, tunnel wall covered
  the sky for 0.4 s on the way there).

A picture has to be built in two frames: the main program gets about 124k
cycles a frame, the rest goes on drawing the picture. Each row of an object
costs about the same however big it is, so the roadside is sparse (build
8): trees every 8 segments and behind the barrier (a near one would cover
most of the screen), signs every 3, bushes every 4. The way into the
tunnel clips each row once for its frame and the hillside round it, and
not at all where it spans the row. In the race test 39 to 92 pictures in 4500 take a third frame, depending on
how the race unfolds (build 13, six races; build 12 had 21 to 47 in four); the
race keeps 60 steps a second when one does.

The reciprocal table for perspective (`inv_z`) kept 3072 distances in 6 KB;
since build 13 it keeps the nearest 960 and `inv()` halves the rest into it,
which made room for the setup screen and the rest. The game needs no SPI RAM or
files on the SD card.

* Rows of the banner (menu and messages) that look like the row before
  share its runs, so the large text costs little of the ring.

## Sound

The engine is generated, not sampled. The kernel's music player is turned off
(`MUSIC_VSYNC_PROCESS=0`) and the game sets the inline mixer's channels
itself every frame:

* channels 1 and 2 play `engine_wave` (made by `tools/make_data.py`: two
  damped firings per cycle), the second just off an octave higher for grit;
* the pitch follows the engine's revs through four gears, with the firing
  rate going from 70 Hz at idle to about 280 Hz;
* the noise channel adds gravel off the road and a little wind on it.

`screenshots/engine.wav` is a recording of a drive through the gears, off
the road and back (`tests/audio.py`).

## Building

    cd default && make

`tools/make_data.py` makes `data/data.inc` (sprites, the 32 car rotations,
hills, reciprocal tables) and `data/track.inc` (the circuit, minimap, racing
line and corner tables).

## Tests

`tests/` drives the ROM in CUzeboxEX through its API: `race.py` drives a
race along the racing line and reports frame rate, ring use, stack and the
places; `drive.py` and `lap.py` report frame rate, ring use and stack, `rows.py` checks every row adds up to
240 pixels with no run under 2, `audio.py` records the engine, and `prof.py`/`pcs.py` profile a build.

`setups.sh` compiles the physics for the PC and compares the car setups and
gearboxes. `online.py` races two
emulated consoles through a private copy of the real Room server on the same
PC, and compares the whole race state on both every few frames (`LEAVER`,
`SLOW` and `SPEED` choose who leaves, stalls and a speed check). It has not
been tried between two real consoles.

## Release and credits

Published on uzenet.us as Room ROM ID `ROADDEM1`; the ROM carries that ID and
its build number (`RoadDemo.c`): raise the build for each release there.
The source release builds on its own: `make` at the top (needs avr-gcc and a
C++ compiler for packrom).

The car physics and computer drivers are ported from RCF1 (`car.c`, `ai.c`);
the circuit, cars and art are RoadDemo's own. The road follows Mot's tutorial "Creating a pseudo 3D racer" on the
Lexaloffle forums; the code is new. The video mode's line timing is taken from
Uzebox video mode 1 by Alec Bourque. GPL-3.0, see `LICENSE`.

