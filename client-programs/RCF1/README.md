# RCF1 build 15: stable menus and truthful connection status

Menu drawing takes a stable copy of the displayed state and clears only the
dirty flags it consumed. A host configuration delivered by the UART pump
during WAIT-screen drawing now retains its CAR-screen redraw. Cursor changes
in title/setup/car/pause/results choices patch a few map bytes without blanking
video or reloading fonts. Purchases and setup choices update their own fields;
identical network setup packets do not redraw the local car menu.

Connection text distinguishes CONNECTING MODULE, CONNECTING TO UZENET,
RETRYING CONNECTION, WAITING FOR HOST, STARTING RACE and RACE IN PROGRESS.
The connected host still has START - OTHERS LATE JOIN. In the browser, first
connect using its network controls, then choose UZENET in the game. All players
should load the same ROM. Physical module firmware is unchanged by this pass.

# RCF1 build 14: UzeVBP mouse timing experiment

The custom reader follows UzeVBP's Hyperkin-compatible latch and clock timing.
Known gamepads retain the stock fast read, with a timed detection probe every
64 polls. A detected mouse enables the second 16-bit axis word on either port.
The existing kernel status buffers hold both words; detection adds one byte.
Four axis-buffer stores replace eight clocks of the short inter-word wait.
The compiled GPIO intervals match the UzeVBP reference for 21 packet cases.

Race polling runs before the fresh-VSync gate so input can replace idle time;
the gate checks remaining sprite preparation time afterward. Mouse data is
captured for this timing experiment; driving controls still consume pad bits.
RCP_HYPERKIN_INPUT=0 builds the stock-reader comparison. Stock SNES_MOUSE
support remains disabled, avoiding its separate polling and movement path.

Four-visible-car/moving-camera stress results: build 13 stock reader 54.0 fps;
build 14 adaptive gamepads 53.9 fps; detected mouse path 44.5 fps. The final
mouse test's maximum update gap is two fields, versus three when polling after
sprite preparation. HSync and UART overrun checks pass. Extended mouse reads
are exercised with an injected signature; physical Hyperkin timing is untested.
The ordinary two-client GP measurement with mouse reads is 59.5/59.9 fps.

# RCF1 build 13: gentler handling candidate

Steering uses five phase steps per four updates instead of six (16.7% slower).
Base acceleration is reduced from 48 to 36; reaching speed 38 from rest now
takes 80 updates instead of 60. Acceleration upgrades use 36/56/80/104/127,
converging on the existing maximum. Tire grip starts at 12/16 of the previous
surface grip and restores one sixteenth per upgrade, reaching full grip at
level four. This tuning applies equally to human and CPU cars.

The original-ROM comparison build explicitly selects RCP_NES_HANDLING=1.
The default game uses the tuned handling. Motion scale, target top speeds,
coasting and collision response retain their existing values.

# RCF1 build 11: one-scanline loading progress

BL5 SD initialization and FAT mounting retain the full-height sync window.
After mount, boot selects one centered scanline: a white baseline, progressively
covered in red according to sectors copied across audio, GUI, tracks and
results assets. The 192-line window returns before the title screen. Existing
emulator fast/normal loading hints remain in place.

The raster reads 224 pixel bytes at six clocks per pixel from compositor
scratch offsets 512..735. SD sector I/O uses 0..511 and loader state starts at
1024. No persistent SRAM is added and the progress ISR never touches SPI.
Unused legacy diagnostic helpers are excluded from the ADPCM build to keep
this release inside the UZE flash limit (61,426 bytes, 14 free).

The native loading test verifies full-height SD setup, a white baseline,
monotonic red fill, exactly one rendered row, 1820-clock HSync and title
restoration. The source validator executes production progress writes across
8192 payload sizes with scratch canaries, and models the actual assembly for
all 225 fill widths including final DAC blanking. Browser boot checks the
one-line window too. Physical hardware remains untested.

# RCF1 build 10: deliberate quit controls

During a race, START opens BACK / QUIT with Back selected. Up/down moves the
cursor; A or START confirms the highlighted choice. B always resumes, even
when Quit is highlighted. Both solo and UzeNet use these two choices.

From race analysis, A, START or B opens CONTINUE / QUIT with Continue selected.
Up/down moves the cursor; A or START confirms. B cancels back to analysis.
Continue advances the host to the next GP round or event setup in the same
UzeNet session. Non-host players can inspect the choices and explicitly leave,
but only the host advances the event after intermission readiness completes.
Network completion/roster service continues while these choices are open,
and remote GP configuration preserves earned state from either results view.

The former immediate B-to-disconnect on results is removed. Car setup and
pre-race navigation retain their existing back controls. Racing and the sprite
budget are unchanged. The program uses 61,370 bytes and persistent SRAM is
unchanged; the additional menu artwork is stored in the SD bank.

# RCF1 build 9: sprite budget and two starting points

Non-local cars and badges yield when fewer than 32 preparation lines remain,
reserving renderer-commit time plus roughly 44,000 foreground cycles for
logic. The local car keeps the original 16-line safety cutoff if its complete
footprint fits the tile pool. Blits stay in slot order and only whole sprites
are skipped. Background and lookup-table construction still finish coherently
because the renderer has one shared tile buffer. This trades additional
occasional sprite omissions for fewer missed gameplay fields; it does not
eliminate the existing tile-pool multiplexing.

All cars now start each new event with two upgrade points. CPU drivers can
still buy one first-level upgrade before the first race. GP earnings and
upgrades carry between its rounds; a new single race or GP clears old scores
and upgrades and starts from two points again.

UzeNet keeps the same session between races. After analysis, the host presses
A/START to select another event, or advance to the next GP round. Other players
stay connected through setup readiness; B leaves the session. The native AVR
harness can verify a second race with RCP_REPEAT_RACE=1 (first finish forced
for the UI test, real menus and protocol for the second start).

# RCF1 build 8: sprite background prefetch

Sprite background tile IDs are prefetched into 32 unused edge-cache scratch
bytes before flash-to-RAM pixel copies. Grouping the gated SPI work leaves
CPU-only copies available while SPI is reserved for video/audio. No persistent
SRAM is added; car artwork stays in flash. Program: 61,338 bytes (102 free).

In matching 511-field emulator samples, ordinary racing improves from 507 to
509 updates (59.5 to 59.8/sec; four missed fields down to two). The deliberately
cold-cache four-car moving-camera fixture improves from 427 to 450 updates
(50.1 to 52.8/sec; 84 missed fields down to 61). Maximum update gaps remain two
fields. These are scenario-specific emulator results; hardware is untested.

Test-only RCP_STAGE_TRACE markers separate foreground work from interrupts.
About 104,000 foreground cycles are available per field. Initial long normal
updates averaged about 127,000 cycles: sprite preparation 60,000, AI/physics
37,000, contact/progress/results 19,000, input/network 2,400. The deeper trace
finds background fetch/copy and blitting cause the sprite spikes, plus about
13,000 cycles for renderer lookup-table construction. Stage the instrumented
native emulator with tools/stage_frame_profiler.py, build the ROM with
RCP_TEST_FLAGS=-DRCP_STAGE_TRACE, run check_network_avr.py with
RCP_STAGE_TRACE=1, then analyze stage-events-0.json with
 tools/analyze_frame_stages.py. Markers compile out of the release ROM.

# RCF1 - races, Grand Prix and car upgrades

Build 7 pipelines foreground SPI reads while retaining SPIF polling and a
conservative HSync gate, removes redundant sprite-blitter padding and decoder
counter updates, and finds sprite RAM indices once per row rather than once
per cell. Initial CPU steering decisions are staggered without changing the
drivers' reaction intervals or skipping physics updates. Deferred initial
decisions hold throttle. SRAM use is unchanged; the program grows four bytes.
In the same 511-field moving-camera fixture used for build 6, missed fields
fall from 100 to 84 and gameplay cadence rises from 48.3 to 50.1 updates/sec;
maximum and 99th-percentile gaps remain two fields (about 33 ms). These are
scenario-specific emulator results. The standalone AVR compositor test checks
all 17 sprite frames, four flip modes and 64 subtile offsets against a pixel
reference, including untouched RAM-tile canaries (4,352 cases).

Build 6 targets camera-boundary timing spikes. Full row-head refreshes read
only the two required columns (50 bytes with the normal HUD, previously 98).
A one-tile vertical scroll reuses cached rows and fetches just two bytes in
one transaction. SRAM use and raster timing stay
unchanged. The frame timing harness records missed fields, maximum update
gaps and the 99th percentile, with an optional moving-camera stress fixture.
In the 511-field four-car moving-camera sample, maximum and 99th-percentile
update gaps dropped from three display fields to two (about 50 to 33 ms).
Missed fields dropped from 157 to 100 and preparation deadline hits from 33
to 2. These are emulator measurements of that fixture, not an all-course or
physical-hardware guarantee.

Build 5 renders the permanent race HUD directly from a 136-byte one-bit ROM
font, including changing digits. It uses zero compositor tiles, freeing the
12 previously occupied cells for cars and effects. Transient banners keep
their existing renderer. The raster retains six clocks per pixel and its
original HUD-to-track scroll phase. HUD values write to SPI only when changed.
When logic finishes just after VSync, the race loop reuses that edge only if
at least 55 preparation lines remain; late edges still wait for a fresh field.
The 32-tile pool can still overflow: four unaligned 16x16 cars may require
36 tiles, so this reduces flicker rather than promising to eliminate it.

Build 2 keeps online cars client-authoritative: the host drives CPU cars,
humans drive their own cars, and incoming remote snapshots snap position,
heading and speed. Racing uses no GGPO, rollback, input timeline or resimulation.
Only setup and intermission use shared readiness gates.

Performance work reduces redundant UART service, batches neighboring route
points into one SPI read and removes repeated wall probes and unnecessary
32-bit motion arithmetic. Physics matched the previous implementation byte
for byte over 896,000 updates on all 14 track variants. The numeric speed HUD
refreshes at 15 Hz; lap and position still refresh every gameplay update.
Solo-online snapshot uploads are reduced while the module maintains its Room
lease and late joiners continue to wait for intermission.

Scripted AVR measurements improved the one-human/three-CPU case from 48.4 to
57.4 updates/sec. Two-human consoles measured 58.5/59.4; four-human samples
ranged from 58.4 to 59.6 depending on the measurement window. The live browser
measured about 60 display frames and 57.7 gameplay
updates/sec with three CPUs. These are short scenario measurements, not a
guarantee of locked 60 FPS or a physical-hardware result. Existing profile-8
module firmware remains compatible.

Track previews show a pre-generated overview of the whole circuit, with a
red grid marker. They use reusable SD tiles through the existing renderer.

During racing, a permanent one-tile row shows position, LAP X/3 and speed;
lap/finish notices temporarily replace these values. The original race music
starts after the countdown; menu.mp3 remains the menu and flyby loop.

START opens a sprite-free in-game menu. Solo offers RESUME, RESTART and QUIT,
and freezes the race clock. Online offers RESUME and QUIT: your car stops while
the race clock and other drivers continue. Up/down selects, A confirms, and
START/B resumes.

Choose SINGLE RACE or GRAND PRIX on the setup menu's EVENT row. Single races
select tracks 01-07 with left/right; SELECT toggles horizontal mirroring. Grand
Prix offers three fixed series of three races, with mirrored rounds for variety:

- GP 01: 01, mirrored 02, 03.
- GP 02: mirrored 04, 05, 06.
- GP 03: 07, mirrored 03, mirrored 01.

CAR SETUP appears before every race. Up/down chooses TOP SPEED, ACCELERATION
or GRIP; A buys an upgrade and START marks you ready. Each bar shows a base
segment and four upgrade levels, costing 2 / 4 / 6 / 8 points. Earn 10 / 6 / 4 / 2
points for places 1-4. The spendable balance is separate from championship
points, so purchases preserve your standing. Solo upgrades persist until reset;
a new network session starts all consoles with the same base cars. Network
purchases and readiness are shared as owner snapshots. New GP events top up each
wallet to 4 points; single races top up to 14. Larger earned balances carry over.
There is no extra starting allowance between GP rounds.

A/START on RACE ANALYSIS opens setup for the next GP round. After race three,
SERIES TOTAL shows final positions from accumulated points, with ties resolved
by car index. B exits the event. Solo finishes still freeze for audio/finish.mp3,
then simulate remaining cars on a black screen without sprite blits.

Copy [the SD-ready UZE](default/RcProAm.uze) to the SD root as RCPROAM.UZE.
Choose LOCAL or UZENET 2P/3P/4P on the title. This development copy uses the
UART-v4 ESP module client from `../../custom-firmware` (game ID `RCF1SNP1`).
Provision the module's saved connection and UART at **57600 baud, 8N1** first;
the game and module must use the same rate. All players need the same ROM
and compatible module firmware. The first seat selects the event and controls
CPU cars. Each console owns its human car; received positions snap directly.
Cable play remains in the original RcProAm project, outside this network ROM.
The release uses 61,434 / 61,440 application bytes with AVR GCC 7.3. Cars remain
in flash, losslessly LZ packed and expanded into existing scratch memory. Dust
particles are disabled in this copy to make room for networking. The fourteen
track variants and menu artwork reside on SD. Mirrors preserve reflected driving
surfaces and routes; existing shared tiles substitute some visual patterns.

Boot keeps the standard 224-line sync window through SD initialization and
SD initialization, then uses one loading line and restores the game's
192-line window before showing the
title. The SD driver clears SPI RAM's pending completion flag before issuing
an SD command. UART receive service continues through vertical equalization.

Build in WSL with `make` in `default/`; the Makefile finds a side-by-side
`~/toolchains/avr-gcc-*/bin` installation, or accepts `CC=/path/to/avr-gcc`.
`python3 tools/run_release_validation.py` includes native 2/3/4-player tests
against the real module endpoint. Hardware and public relay testing are still
required before treating this as a multiplayer release.

The paired AVR emulator run passed SD boot at 224 lines, restoration to 192,
title navigation, matchmaking, car purchases/readiness, the load barrier,
flyby/countdown, and 180 driving frames. It recorded zero UART overruns and
zero late frame preparations, with 82/85 bytes minimum stack headroom. Native
tests cover two, three and four seats, retransmission, sequence wrapping,
VSync during receive, stale packets, ownership, timeouts and final standings.
See `build/network-avr/results.json` and `build/network-native.log`.

Menu music loops audio/menu.mp3; racing plays the original two-minute loop
preserved in audio/title_scanline_source.wav. Each race tours the track before the supplied
count_down.mp3 sequence. Three-lap feedback uses a single checkered row with
solid, padded text, and passing badges remain quiet for the first ten seconds.
See [track/build details](docs/TRACK_SELECT.md) and [results details](docs/RACE_ANALYSIS.md).

---

# RCProAm â€” Pass 237: grass and sand caps, softer contact, race positions

* **Grass** now mostly caps top speed: about 62% of road speed with both sides
  on grass. It only slows the car harder when the car arrives above that cap.
  **Sand** is double grass: about 25%.
* **Car contact** has less bounce: restitution 1/4 (was 1/2) and a smaller
  sideways shove.
* **Laps and positions** are tracked. When a car gains or loses a place, a
  badge with its new position flashes over it (1 frame on, 1 off): green for a
  gained place, red for a lost one.

See `docs/PASS237_SURFACES_CONTACT_POSITIONS.md`.

---

# RCProAm â€” Pass 236: GUI art in SPI RAM

* **GUI art:** the READY/SET/GO lettering and the menu font are loaded from
  `RCPROAM.UZE` into SPI RAM at boot. They are drawn as fixed RAM-tile cells
  that keep their pixels from frame to frame. This frees about 1.9 KB of flash.
* **SRAM:** the RAM-tile pool is now 32 tiles, and the sprite footprints live
  in frame-scratch memory. Stack headroom in a menu â†’ race run went from 21 to
  188 bytes.
* **Grid:** the start-grid cars sit on the tile grid, so READY and SET show all
  four cars with no flicker. The SETUP heading was removed so every menu screen
  fits in 32 tiles.

See `docs/PASS236_SPI_GUI_ART.md`.

---

# RCProAm â€” Pass 235: RAM-tile multiplexing and particles

* **Multiplexing:** 8 sprite slots alternate their RAM-tile claim order every
  frame, so more sprites than the pool holds still all show (with flicker)
  instead of disappearing. A sprite is drawn whole or skipped.
* **Particles:** 4 particle slots always claim last and draw on top, and are
  dropped first on busy frames. Dust comes from especially hard power slides;
  the tire frame is ready for wrecks.
* **Deadline guards:** a late frame loses its sprites rather than ever showing
  a half-built raster.

See `docs/PASS235_RAMTILE_MULTIPLEX_PARTICLES.md`.

---

# RCProAm â€” Pass 234: title, setup, preview and UzeNet

The game opens with **LOCAL** and **UZENET**. Local setup offers solo,
two controllers, UART cable host and cable join. Choose AI difficulty and
camera, then preview the installed track before racing. Up/down selects,
left/right changes a setting, A/START confirms, and B returns.
**SELECT + START** leaves a race for the title screen.

UzeNet uses the ESP's configured certificate/TLS connection and Room's
four-slot deterministic input protocol, under the distinct ROM ID `RCPROAM1`.
Online supports two to four consoles; unoccupied cars remain AI. The lowest
occupied seat chooses setup. The Room profile and TLS/departure patches must
be applied and the server rebuilt before online matchmaking works. The local
UzeNet source has been updated; the deployed service still needs that build.

See [implementation, server setup and validation](docs/PASS234_FRONTEND_UZENET.md).

![Title, setup and track preview](assets/frontend_preview.png)

---

# RCProAm â€” Pass 233: UART cable race

Two consoles can now race two human cars plus two AI cars over the same
9600-baud direct Uzelink setup as Catacombs of the Damned. Press **LEFT + START**
on the host (red car) and **RIGHT + START** on the joiner (green car). Each
console follows its own player. **SELECT + START** returns to solo play.
Shared inputs, restarts and difficulty changes use a delayed, retried lockstep
protocol. See [setup, implementation and validation](docs/PASS233_UART_LINK.md).

---

# RCProAm â€” Pass 232: race-start banner, human AI steering

* **Race start:** each race opens with a READY â†’ SET â†’ GO banner (start-light
  tree on a checkered strip). It sits in a top-of-screen band streamed from its
  own SPI map; there is no raster change. Cars are held until GO, then the
  banner slides off to the left and the camera takes over smoothly.
* **AI steering:** opponents steer like a player: one tap or hold per
  decision, never left-right flicks. Easy is now about 31.8 s per lap (Normal
  30.0 s, Hard 28.7 s); it was 37â€“97 s before.

See `docs/PASS232_BANNER_BAND_HUMAN_STEERING.md`.

---

# RCProAm â€” Pass 231: synthesized speed-tiered motor audio

The engine loop is now a subtle, modulated square-wave buzz synthesized for
this game, with low/medium/high pitch tiers selected from player speed using
hysteresis. It shares the existing SFX voice: player skids and impacts replace
the engine, which resumes at the current speed tier after the effect. The three
game-volume preview files are `audio/engine-low_game_preview.wav`,
`audio/engine-medium_game_preview.wav`, and `audio/engine-high_game_preview.wav`.
Run `make audio` to regenerate the loops and packed audio image.

No video mode, raster, or scanline source changed. See
`docs/PASS231_PROCEDURAL_MOTOR_AUDIO.md`.

---

# RCProAm â€” Pass 232: portable project-root validation

The build-layout validator now accepts the project folder name regardless of
case, matching Windows and Linux checkout behavior. The full `make validate`
target passes from the current `RcProAm` checkout. This is a validation-only
change; gameplay, audio, video mode, and raster code are unchanged.

---

# RCProAm â€” Pass 230: human-paced AI and difficulty levels

AI now updates its steering less often, holds corrections for several frames,
and uses a small hysteresis band to avoid rapid steering toggles. The three
levels are **Easy** (default, about 4.5â€“5 decisions/s, slower pace, more
mistakes, weak rubber band), **Normal** (about 6/s), and **Hard** (about
7.5â€“8.5/s, closer to full pace). Press **A** to cycle Easy â†’ Normal â†’ Hard
during a race.

A better motor-only candidate was found: Freesound's [Toy Car pack](https://freesound.org/people/JeroenWals/packs/33263/) has separate slow-soft and long spinning electric toy-motor recordings; the individual pages mark them CC0. They were recorded spinning a toy motor rather than driving on a noisy track. They still need to be auditioned and loop-edited before integration. The SFX stream remains reserved for player skid and impact sounds.

No video mode, raster, or scanline code changed. See
`docs/PASS230_HUMAN_AI_AND_MOTOR_AUDIO.md`.

---

# RCProAm â€” Pass 229: three camera positions

SELECT now cycles **normal look-ahead â†’ farther look-ahead â†’ centered â†’ normal**.
Normal look-ahead remains the default. Both look-ahead modes still ease smoothly
toward the racing line; centered mode eases the lead back to zero.

The player already owns the SFX lane: short skid effects wait for it to become
free, while a player hard impact replaces a current player effect. AI cars do
not trigger SFX. See `docs/PASS229_CAMERA_AUDIO_PLAN.md` for the engine-sound
recommendation and the current mixer constraint.

No video mode, raster, or scanline code changed.

---

# RCProAm â€” Pass 228: soft kerb bump response

Kerbs remain traversable. On first entering a kerb, the affected side gets a
one-shot, low-energy jolt: a quarter-unit speed scrub plus a brief tire-slip and
small body-heading kick away from that edge. Hitting with both sides together
keeps the response symmetric. The effect triggers once per kerb entry, so riding
along a kerb does not repeatedly bounce the car. Wall collision remains limited
to `RCP_SURF_WALL`.

This is a top-down approximation: it models the chassis/tire disturbance, not a
visible vertical hop. No video mode, raster, or scanline code changed. See
`docs/PASS228_KERB_BUMP.md`.

---

# RCProAm â€” Pass 227: gentler kerb-to-grass tire response

One-sided grass contact now creates mild differential tire slip instead of a
heading command that yaws the whole car into the grass. Grass still costs speed,
but its one-side speed cut and drag are reduced, and the grip average retains
more of the road-side tire's influence. Kerbs now apply a small speed cut and
rolling drag as a transition before grass. Sand retains its existing speed and grip penalties; walls remain unchanged.

This pass only changes `car_physics.c` and its interface comments. Video mode,
raster scheduling, and scanline code are untouched. See
`docs/PASS227_TIRE_SCRUB_KERB_TRANSITION.md`.

---

# RCProAm â€” Pass 226: no-clip audio, working SFX, look-ahead camera

The audio can no longer clip:
* Decoded music peaks at 65 after a soft look-ahead peak limiter, and SFX peak
  at 51. With segment 0's +8 DC offset that totals 124 â‰¤ 127, so the mixer sum
  can never saturate, and no ADPCM accumulator wraps.
* Both volumes are 255; the headroom is in the data. Rebuild it with
  `make audio`.

The harsh "clipping" on skids came from the SFX trigger: it started effects
with an empty FIFO, so they decoded garbage. Effects now play bit-exactly. A
Timer1 edge case in the SPI gate that could corrupt music during scrolling is
also fixed.

The new look-ahead camera (on by default, SELECT toggles) leads the view up
the racing line, scaled by speed and eased into corners. See
`docs/PASS226_AUDIO_HEADROOM_CAMERA.md`.

---

# RCProAm â€” Passes 224â€“225: AI opponents, real car contact, map in SPI RAM

Cars 1-3 are now AI drivers. Each one produces pad input for the same NES
physics the player uses, so they slide and scrub like the player does. They
follow a minimum-curvature racing line, and steering accounts for the slide.
There are three personalities, with reaction time, line wander, occasional
mistakes, passing, and only a mild rubber band. A car that gets stuck goes
back on the line.

Car-to-car contact is a real two-body impulse between capsule-shaped cars:
* a rear-end shoves the car ahead forward;
* a hit to the rear quarter spins the car;
* side-by-side rubbing only nudges both cars.

The track map moved from flash to SPI RAM. Physics reads a 4Ã—4-tile window in
one HSync-gated transaction. A race in that gate, which could corrupt the music
stream, is fixed. The game loop now prepares camera and sprites before running
logic, so a heavy logic frame can only drop a frame and can no longer crash the
raster. See `docs/PASS225_AI_CONTACT_SPI_MAP.md`.

---

# RCProAm â€” Pass 223: NES physics, surfaces and walls

The player car drives with a bit-exact port of R.C. Pro-Am's own motion code.
That covers the steering ramp, the 8.8 speed model, the lateral-slip
powerslide, the FC00 vector table, recoil and the wall impact response. It is
verified frame-for-frame against the original 6502 routines
(`tools/nes_equiv`). New on top: a per-tile surface map (road, kerb, sand,
grass, wall) sampled at the car's left and right sides, solid walls, and a
camera that follows the player. B = gas, Left/Right = steer, START = back to
the grid. See `docs/PASS223_NES_PHYSICS_SURFACES.md`.

---

# RCProAm â€” Pass 222: assembly palette compositor

The C car compositor is replaced by an assembly blitter modeled on Mode 3's
`BlitSpritePart`. It uses packed 4bpp frames with per-car palettes and X/Y
flip for all 64 orientations, and RAM tiles plus the palette sit on
256-byte-aligned SRAM. Foreground work dropped from ~90k to ~56k cycles per
frame, and in testing no frames were dropped (previously 62 of 600). See
`docs/PASS222_ASM_PALETTE_COMPOSITOR.md`.

---

# RCProAm â€” Pass 221: sync, sprite, and audio fixes for the fused raster

Pass 220's black screen was missing vertical sync: the MegaBomber-derived
stock-ABI mixer never raised SYNC on pre/post-equalizing pulses. Pass 221 fixes
that and several issues found once the picture came back. Fused lines now
measure exactly 1820 clocks. Cars render whole, the leftmost tile no longer
corrupts, and music plays bit-exact through segment changes with SFX. See
`docs/PASS221_SYNC_VRAM_AUDIO_FIXES.md`.

---

# RCProAm â€” Pass 220: fused ADPCM + SPI-VRAM, 224x192

Pass 220 integrates the MegaBomber-derived scanline ADPCM scheduler with the
Mode-18 VRAM spool-up instead of decoding/refilling audio during VBlank. Visible
lines use a fixed cycle schedule: ADPCM/audio SPI first, then VRAM READ/address
setup while precomputed row state advances, then the six-clock pixel renderer.
The first bring-up is deliberately 224 pixels wide; 95 of the recovered 96 clocks are
a fixed left-side porch (one clock pays for the required absolute renderer CALL) and do not consume sprite-compositor time.

Music is restored to full 15,180 Hz 4-bit ADPCM, skid SFX remain 2-bit, and the
packed appended image is 944,128 bytes. The PCM ring/refill path is not linked.
The immutable test-track map is read from flash during sprite composition, so
scrolling performs no foreground SPI reads. Bulk startup loading uses zero
active video lines rather than repeating a short diagnostic raster.

See `docs/PASS220_FUSED_ADPCM_VRAM_224.md`. Build normally from `default/` with
`make clean && make`; the standard `avr-size -C --mcu=atmega644` report remains.

---

# RCProAm â€” Pass 218: stock-HSync direct-PCM audio

Pass 217 proved that replacing `update_sound` was not safe on hardware: HSync
was wrong even while the staged decoder was silent, and the machine crashed
when decode started. Pass 218 removes that mixer completely.

The default build now keeps the hardware-proven Pass-205
`soundMixerVsyncControl.s` HSync output path byte-for-byte. Music is expanded
offline to unsigned 8-bit PCM at 15,720 Hz (262 samples x 60 Hz) and copied
from SPI RAM into the stock two-bank PCM ring during VSync. Normal music costs
only one 262-byte sequential SPI read per frame; there is no runtime ADPCM
decode. A/B still trigger the short/long skid PCM effects, mixed only while an
effect is active. If foreground preparation ever overruns into VSync, PCM time
is advanced while that refill is dropped, so the music cannot progressively
slow down as the old ADPCM-buffer experiment did.

Startup loading now uses a 24-line, SPI-free, pass138-timed diagnostic raster.
It generates real conventional HSync pulses instead of simply returning from
the video mode, and the diskio+micro-FAT copy is no longer throttled by one
`WaitVsync` per 16 sectors. It copies 32 sectors per call continuously while
video interrupts maintain the short raster. The appended `title.pcm` package is
about 1.9 MiB and uses the existing 4 MiB SPI RAM profile.

The four cars still share the single red direct-8bpp 17-frame set to preserve
flash headroom; the Pass-169/205 scrolling, 36-RAM-tile compositor, and active
240x192 raster are otherwise unchanged.

Build normally from `RCProAm/default/` with `make clean && make`; the Makefile
still prints the standard `avr-size -C --mcu=atmega644` Program/Data report.

Hardware checkpoints for this pass: loader HSync should be stable immediately,
the loader should complete substantially faster, the track/cars should remain
stable while scrolling, and music should run at normal speed without the old
clicky starvation. A/B exercise the PCM SFX path.

---

# Pass 204 - Pass169 allocator + call-free palette pair LUT

Pass204 backs out the Pass203 per-run assembly helper. It keeps the actual Pass169 four-car/36-tile allocator and fresh-VSync scheduler, but expands each packed source byte through a 256-entry 16-bit pair LUT for the selected Red/Green/Blue/White palette. The inner palette path is call-free: one packed byte produces two final BBGGGRRR pixels.

# Pass 202 - Pass 169 allocator rollback with palette cars

The normal build is based on the actual hardware-working Pass 169 four-car /
36-RAM-tile path. Its mode core, header, and raster glue are byte-identical to
Pass 169. The only sprite-side change is packed 4-bpp car pixels with explicit
red, green, blue, and white palettes. See
`docs/PASS202_PASS169_ALLOCATOR_ROLLBACK.md`.

# Pass 169

- Corrects frame scheduling: `WaitVsync(1)` is at the start of the loop; game logic -> camera preparation -> `ProcessSpritesCustom()` now runs without a synchronization wait in between.
- Clarifies that `RAM_TILES_COUNT=0` disables only the stock kernel/Mode-3 pool; the custom 36-tile `rcproam_vm_ram_tiles[]` pool remains intact.
- Confirms sprite background pixels are copied from flash. SPI RAM is read only for mutable map/VRAM tile IDs, with horizontally adjacent IDs batched in one sequential transaction.
- Keeps Pass 162 smooth scrolling, Pass 164 HSync cadence, Pass 165 RAM-chain fix, 24-tile visible height, and the four-car/36-custom-RAM-tile stress test.

## Pass 167

- Sprite processing is now an explicit user-code call (`ProcessSpritesCustom()`);
  there is no automatic sprite blit in `VideoModeVsync()`.
- The game/input update is pipelined before `WaitVsync(1)`, so the custom
  compositor is the first substantial work after the active raster ends.
- Four-car RAM-tile allocation no longer scans the large bounding rectangle
  between distant cars. It inserts only actually touched cells into the sorted
  current-frame list and uses binary lookup while compositing.
- Sprite background map IDs now come from the actual SPI-RAM map. Two or three
  horizontally adjacent IDs are fetched in one sequential SPI transaction.
- First-two-tile row-head refresh likewise fetches both neighboring IDs before
  closing the SPI read.
- `RcProAmVmResetRamTiles()` no longer clears 25 row offsets that the stream
  builder immediately overwrites.
- 36 RAM tiles remain enabled for the four-car stress test; Pass 162/164/165
  renderer fixes remain unchanged.

See `docs/PASS167_MANUAL_SPRITE_PROCESSOR.md`.

---


## Pass 166

- Four independently bouncing 16x16 cars.
- `RCPROAM_VM_RAM_TILES` raised from 24 to 36, the exact worst-case requirement
  for four disjoint cars at a 3x3 fine-scroll footprint each.
- One current-frame RAM-tile union, still single-buffered and row-major.
- Overlapping cars share RAM tiles; no old sprite-coordinate restoration.
- Pass 162 smooth X scroll, pass 164 HSync cadence, and pass 165 RAM chaining
  are unchanged.

# R.C. Pro-Am SPI-VRAM port â€” Pass 165

Pass 165 fixes the incomplete 16x16 RAM-tile sprite without changing the
Pass 164 raster timing or the Pass 162 scrolling fix.

The RAM->RAM transition loops used `cpse r18,r1` to test whether the next
override gap was zero. That is invalid immediately after `mul r19,r22`: AVR
`MUL` stores the high byte of `ram_tile_index * 64` in r1. For indices 0..3
that high byte happens to be zero, but index 4 produces 0x0100, so r1 becomes
1. Adjacent overrides then falsely take the RAM->ROM path. A 3x3 sprite
rectangle therefore commonly rendered indices 0,1,2 on its first source row
and index 3 on the next row, then lost index 4 onward.

Both aligned and fine-X loops now compare the gap against r24 instead. r24 is
the video shell's persistent zero constant: it is cleared before the first
visible line and again after every rendered line, and the hot renderer does not
modify it. `CPSE r18,r24` has exactly the same cycle cost as the old instruction,
so HSync cadence and six-cycle pixel timing are unchanged.

The mode remains 240x192 (30x24 tiles), uses one RAM-tile pool and one current-
frame list, and does not restore or compensate old sprite coordinates.

---

# Pass 164 - exact HSync cadence restoration

Pass163 showed that reducing the raster to 192 lines did not cure the partial
RAM-tile sprite and exposed a badly truncated final scanline.  A fresh cycle
audit against the hardware-proven pass151 line found the RAM-capable scanline
path was still two CPU clocks too long from HSync to HSync.

Pass164 removes exactly those two clocks from the post-render blanking wait
(`WAIT 25 -> 23`).  This occurs after the 240th pixel is already blanked, so
the pass162 horizontal-scroll pipeline and every six-clock pixel slot are
unchanged.  The 240x192 / 30x24 geometry and single `ram_tiles[]` pool are
retained.

The RAM-tile list/stream path was also exhaustively modeled for every fine-X
phase and every legal 2/3-column 16x16 sprite footprint.  Every allocated
entry reaches the renderer; the deterministic row-major builder does not drop
the bottom/right RAM tiles.  The observed partial car is therefore not caused
by the 24-entry list filling or losing entries.

See `docs/PASS164_HSYNC_CADENCE_FIX.md`.

# Pass 163 - 24-tile-high timing/headroom test

The active raster is now 240x192 (30x24 tiles), with 25 source rows for fine-Y.
This gives the single-buffer sprite/RAM-tile rebuild 32 extra non-active scanlines per
frame while preserving pass162 horizontal fine-scroll timing.  Sprite coordinates remain
entirely user-owned and the current frame is rebuilt from scratch.

See `docs/PASS163_192_LINE_VBLANK_HEADROOM.md`.

# Pass 147 â€” direct coarse-camera scalar

Pass147 keeps the hardware-proven pass141 raster, pass139 SPI stream, and local
VSYNC mixer.  Coarse scrolling no longer relies on the 29-entry row-address
table: foreground publishes one atomic `rcproam_vm_test_camera_base`, and the
assembly renderer loads it directly on every scanline.  The replacement setup
is exactly 21 cycles, matching the previous row-table lookup.

The synthetic map also changes tile ID every column so an 8-pixel RIGHT/LEFT
step is visually unmistakable.

# Pass 146 - cli() link fix

Pass146 fixes the pass145 link error by including `<avr/interrupt.h>` before using `cli()` in the direct camera publisher. The renderer, SPI scanout, camera math, and input behavior are otherwise unchanged.

# Pass 145: direct coarse-camera publication

Pressing RIGHT in pass144 updated SRAM but did not move the raster. Pass145 bypasses the general camera state/clamp and publishes the exact 64x64 test-map row starts directly to the renderer's live row table.

# Pass143 â€” explicit controller polling for coarse scroll

Pass142 proved the SPI/flash renderer stayed stable, but the D-pad did not move the camera. The camera row-address path itself was live; the foreground was relying on the kernel VSYNC controller hook even though this custom full-frame mode publishes its own VSYNC.

Pass144 fixes the explicit input poll to use the kernel-exported `ReadControllers()` API: `CONTROLLERS_VSYNC_READ=0`, then once per frame `ReadControllers(); pad=ReadJoypad(0);`. D-pad still scrolls in 8-pixel steps and START resets to 0,0. Video/mixer/SPI raster timing is unchanged from Pass142/Pass141.

# Pass 141 â€” flash renderer frame-state fix

Hardware on pass140 showed patterned test tiles only intermittently with most of the screen black. The cause was register corruption inside the new flash renderer: it overwrote `r22` (Mode23 row-state reload = 2) with 64 and `r23` (visible-line limit = 224) with the 30-tile loop counter. Pass141 moves those renderer temporaries to `r18` and `r19` and leaves the pass139/pass140 SPI and six-clock pixel timing unchanged.

The default build still renders the synthetic `test_tiles[]`; real R.C. Pro-Am graphics are intentionally not enabled yet. `make spi-ids` and `make control240` remain hardware-proven fallbacks.

# RCProAm - Pass 140

Hardware-stable pass139 SPI tile-ID scanout is retained, but the default raster now uses each raw SPI map ID to fetch the corresponding 8x8 direct-color row from AVR flash. The stock local VSYNC mixer remains unchanged. Fine-X scrolling, RAM-tile overrides, and ADPCM4 are still disabled.

Default build: `make` (SPI map -> flash tile pixels).
Pass139 fallback: `make spi-ids` (colored tile-ID blocks).
Known-good pass138 fallback: `make control240` (solid white).

# RCProAm - Pass 139

Hardware-stable 240x224 / 6-clock custom-mode shell with the bundled stock VSYNC control mixer. Pass139 reconnects sequential SPI-RAM tilemap reads only; each 8-pixel tile is shown as a diagnostic color derived directly from its tile ID.

Default build: `make` (SPI tile-ID diagnostic).
Known-good fallback: `make control240` (solid-white 240px pass138 raster).

# RCProAm Uzebox custom video mode â€” pass 138

Pass 137 established a stable hardware baseline using the conventional Mode23
frame shell plus a bundled stock VSYNC mixer. Pass 138 keeps that exact shell
and audio path but changes the default diagnostic to **240 pixels at 6 AVR
clocks per pixel**, with SPI/tile fetching still disabled. `make control128`
restores the pass137 128-pixel control raster.

## Current hardware diagnostic: Pass 134

Pass 134 leaves the stable Mode23 diagnostic shell unchanged and isolates the sound path. Plain `make` now uses the ordinary Uzebox VSYNC mixer. `make adpcm4` selects the MegaBomber-derived ADPCM4 path with explicit GPIOR/split-SPI initialization. See `docs/PASS134_AUDIO_ISOLATION.md`.

Build from the conventional project root:

```sh
cd RCProAm/default
make clean && make
```

Pass131 intentionally uses the proven Mode12/Mode23 full-frame shell and a
fixed 128-pixel white diagnostic row. It does not use SPI VRAM during active
video. See `docs/PASS131_MODE23_SHELL_DIAG.md`.

The project root remains `RCProAm/` for subsequent passes.
## Pass137 control-build note

The plain diagnostic build now uses the bundled `scanlineMixer/soundMixerVsyncControl.s`
rather than a global-kernel sound object. Its symbols are checked with `avr-nm`
before link. Build from `RCProAm/default/` with `make clean && make`.

## Pass 148

Pass148 converts the hardware-proven pass147 coarse camera into true one-pixel
X/Y scrolling. The D-pad moves one pixel per frame. Horizontal fine scroll
uses a 31-source-tile ROM-only pipeline while retaining the six-clock pixel
cadence; vertical fine scroll selects the correct source tile row and flash
pixel row on every scanline. The local stock VSYNC mixer and all earlier
control targets remain available.

## Pass 149
Fixes the AVR assembler rejection in pass148 (`andi r10,7`). The row-byte offset now uses legal high-register `r16`, is copied to `r10`, and the setup filler is reduced by one clock so the proven 48-cycle setup timing is unchanged. `make validate` now also scans assembly for illegal low-register immediate instructions.

## Pass150: supplied racetrack graphics

The 1024x1024 supplied racetrack image is now the active map. It is a 128x128
8x8-tile map with exactly 195 unique tiles. Pixels are converted to Uzebox
BBGGGRRR; the unique tile count remains 195 after conversion. The 16K map is
copied to SPI RAM at startup and the 12,480-byte tile set stays in flash. The
pass149 one-pixel X/Y scrolling raster is retained.


## Pass 151 â€” streamed tile multiplier fix

The 128-cell track-map stride and 64-byte graphics-tile size are now kept
separate in the hot scanline setup. Pass150 left `r18=128` after calculating
the SPI map row, while the renderer uses `mul r17,r18` for the flash tile
offset. This doubled every streamed tile offset. Pass151 restores `r18=64`
before the raster without changing the 21-cycle setup budget.

## Pass 152 - RAM-tile sprite overlay test

Pass 152 keeps the pass151 128x128 racetrack/fine-scroll baseline and re-enables
cycle-neutral ROM/RAM source switching in the six-clock renderer. The supplied
16x16 test car is stored as `assets/test_sprite.png`; RGB 255,0,212 is treated
as transparent and the remaining pixels are converted to BBGGGRRR.

The sprite is fixed at screen (112,104) for the hardware test. During VBlank,
its opaque pixels are composited into copies of the underlying track tiles in
the existing 24-tile SRAM override pool. Fine X/Y scrolling can make a 16x16
sprite touch at most 3x3 = 9 source tiles, leaving substantial headroom. The
visible raster still streams tile IDs from SPI RAM and switches between flash
and SRAM tile pixels without changing the six-cycle-per-pixel cadence.


## Pass 153
- Fixes pass152 link failure by changing the out-of-range hot-renderer `RCALL` to absolute `CALL`; WAIT 35 -> 34 keeps video timing unchanged.
- The 16x16 transparent test car now bounces around the visible 240x224 screen at 1 pixel/frame.
- Car bounds are screen-space X 0..224 / Y 0..208; D-pad still scrolls the track independently.


## Pass154: absolute HSync calls + bouncing sprite

The RAM-tile sprite renderer pushed the included video-mode body beyond AVR RCALL range to the kernel `hsync_pulse` routine. Both active HSync calls now use absolute `CALL`. The per-line +1 cycle is paid back by changing the sprite-path pre-render wait from 34 to 33 clocks. At frame end, the old `NOP + RCALL` (1+3 clocks) is replaced by one `CALL` (4 clocks), so frame-end timing is unchanged. The 16x16 test car continues moving at one pixel/frame and bounces in screen space at x=0..224 and y=0..208 while the 128x128-tile track scrolls independently.


## Pass155: double-buffered bouncing sprite overlay

Pass154 exposed a coherency bug in the dynamic RAM-tile path: foreground sprite
preparation rewrote the same RAM tiles, row streams, and computed hot-row jump
targets that the visible raster could still be consuming. If preparation ran
past VBlank, a partially rebuilt target/stream could send the raster through an
invalid path and produce the observed sprite tearing, blue diagnostic flash,
HSync loss, and reset.

Pass155 keeps the pass151 raster cadence but makes dynamic overlay publication
transactional:

* the physical 24-tile allocation is split into two 12-tile banks;
* each 16x16 sprite frame uses at most 9 tiles in the inactive bank;
* hot-row descriptors and successor streams are also double-buffered;
* the old 464-byte edge-pixel cache is removed and the first two edge pixels are
  loaded directly from the already staged ROM/RAM pointers in a balanced
  18-cycle block;
* active hot-row/RAM bases, fine X/Y, and SPI camera base are swapped together
  under one short interrupt lock;
* the test track's row-head bytes come directly from its PROGMEM source during
  sprite preparation, so the foreground no longer touches the SPI bus after the
  initial map upload.

This means sprite preparation may be interrupted by an entire visible frame
without corrupting the frame currently on screen. The car remains a 16x16
screen-space Pong-ball test and bounces at X=0..224, Y=0..208 while the D-pad
scrolls the track independently.


## Pass156 edge-cache link fix
Removed the last live `rcproam_vm_edge_pixels` relocation left in the legacy prime helper after pass155 eliminated that cache. The bouncing double-buffered 16x16 sprite test is otherwise unchanged.


## Pass 157 RAM budget fix
The double-buffered sprite build now consistently uses 12 RAM tiles per bank. The stale Makefile override of 24 was allocating 48 physical tiles and overflowing the ATmega644 SRAM. This frees 1536 bytes without changing video timing or sprite behavior.


## Pass158 sprite completeness + smooth-scroll VBlank budget

Pass158 keeps the pass157 double-buffered 12+12 RAM-tile overlay but replaces
the per-pixel RAM-tile lookup with a deterministic row-major 2x2/3x3 sprite
rectangle.  The lower-right source cell is therefore always allocated.  The
row stream is built in one linear pass, and 29-row camera/head metadata is only
rebuilt when the camera crosses an 8-pixel tile boundary.  Fine X/Y still
publish every frame.  This reduces foreground work enough to keep 1-pixel
horizontal scrolling in the VBlank budget while the car moves every frame.

## Pass159 frame-preparation speed pass
Pass159 keeps the pass158 renderer but reduces moving-sprite frame-preparation CPU time: one-pass background/sprite compositing, direct row-major RAM-tile allocation, sparse hot-row construction for the 2-3 sprite rows, and targeted `-O2` for the foreground builders. This is intended to restore pass151-like one-pixel camera smoothness while retaining the bouncing transparent sprite.

### Pass160: restore smooth fine-X foreground budget
Pass159's branch-heavy one-pass compositor was slower on AVR than expected. Pass160 keeps the sparse hot-row builder but restores block-oriented sprite preparation: each touched background tile is copied with `memcpy_P`, fully opaque 8-pixel sprite halves are copied as runs, and only partial transparency spans use bit tests. Visible raster timing is unchanged.


## Pass161: single-buffer RAM-tile scratch pool

See `docs/PASS161_SINGLE_BUFFER_RAM_TILES.md`. Pass161 removes the two-bank
sprite state. RAM tiles and their source-cell list are rebuilt from scratch
every frame from user-supplied sprite coordinates; no old sprite coordinate is
restored or adjusted. The default pool returns to 24 tiles and remains
compile-time configurable (including 45 when a game SRAM budget allows it).

## Pass 162 - aligned-X SPI pipeline fix

Pass 161 exposed the real horizontal-scroll regression.  The RAM-tile renderer
introduced in pass 152 launched logical tile2 before the aligned path had used
the already-received logical tile1 ID.  The aligned loop then overwrote tile1
with tile2 on its first pixel, producing a source sequence beginning
`tile0, tile2, tile3...`.  Fine-X phases 1..7 use the staged tile1 pointer and
therefore looked correct; the error appeared when X wrapped back to phase 0,
which explains the periodic pop and left-edge discontinuity.

The hot entry now launches tile2 only for nonzero fine X.  At fine X == 0 it
keeps tile1 in SPDR until the aligned tile0 loop consumes it.  `CPSE` makes both
paths equal-time, and the preceding wait is shortened by one clock so visible
pixel phase and six-clock pixel cadence are unchanged.  The pass161 single RAM
tile pool/list design is otherwise unchanged.


## Pass 169 - 36-tile phase-lock / stale-VSync recovery

The four test cars begin on 8-pixel boundaries. With camera fine X/Y both zero, their
+/-1 movement is phase-locked: seven frames out of eight require the full 36 RAM tiles.
A moving Y camera changes that phase and commonly reduces the footprint to 33 or fewer.
This exposed a near-budget failure that looked coordinate-specific.

The main loop now waits for a **fresh** VSync edge. If frame preparation has already
run through a VSync, the pending stale flag is discarded and the following edge is used.
That converts an overrun into a dropped frame instead of immediately starting another
rebuild against the single live scratch buffer.

The custom sprite allocator was also shortened: it constructs the RAM-tile list directly
in row-major order from at most 12 candidate columns per source row, and temporarily
reuses `row_start[]` as a per-row RAM-list index. This removes global sorted insertion
and whole-list binary searches without allocating more persistent SRAM.

## Pass 205 - direct 8bpp four-color cars
Runtime palette expansion is removed from the hardware diagnostic. Four full
17-frame red/green/blue/white direct-color car sets are stored in flash and the
Pass169 custom four-car/36-tile compositor copies final BBGGGRRR bytes directly.
See `docs/PASS205_DIRECT_8BPP_CARS.md`.

## Pass206 buffered music + SFX

Pass206 keeps the hardware-stable Pass205 direct-8bpp four-car/36-RAM-tile
video path and adds VSync-buffered 15,720 Hz audio. Title music and both skid
SFX are 4-bit ADPCM in the appended UZE payload loaded by a self-contained
FAT16/FAT32 reader. The existing 2x262-byte VSYNC PCM ring is reused, so audio
performs no SPI-RAM reads during visible raster time. A/B trigger short/long
skids. `make video-only` retains the Pass205-style non-audio fallback.


## Pass207 buffered-audio kernel ABI fix

Fixes the Pass206 compile error by using the kernel's canonical pointer type for
`mix_pos`. The audio module no longer redeclares the stock mix-ring symbols, and
`M18AudioStart()` initializes the cursor with `mix_pos = mix_buf`. Runtime audio
and video behavior are otherwise unchanged.

## Pass 208 - incremental buffered-audio loader

The Pass-207 synchronous ~1 MB SD-to-SPI preload is replaced by a bounded
Begin/Step state machine.  The loader copies at most 16 sectors (8 KiB) after
each fresh VSync while the video mode remains in its SPI-free diagnostic state.
This restores the scheduling style of the earlier self-contained FAT loader
that reached gameplay on hardware, without changing the Pass-205 direct-8bpp
four-car compositor or the Pass-206 buffered ADPCM runtime.

Loader stage colours are retained to localize any remaining startup problem:
0x1c FAT init, 0x03 SPI size, 0xfc open, 0xa8 seek, alternating 0xe3/0x6d copy,
0xff verify and 0x24 complete.  Terminal errors display 0xe1..0xe5.

## Pass 209 - kernel Petit FatFs preload

Pass208 hardware remained at diagnostic 0x1C, proving the private raw-SD/FAT
initializer never returned. Pass209 removes that implementation from the active
build and uses the Uzebox kernel's own petitfatfs/pff.c + diskio.c instead.
The loader mounts the SD card, opens RCPROAM.UZE, seeks to the appended audio at
121*512 bytes, reads 512-byte sectors into the existing Mode-18 RAM-tile scratch
buffer, and copies 16 sectors per frame into SPI RAM. Pass205 video and Pass206
buffered decoding are otherwise unchanged.

## Pass 210 - diskio + micro-FAT loader

The full Petit FatFs layer from Pass209 exceeded the 60 KiB UZE program area.
Pass210 retains the kernel's proven `diskio.c` SD transport but replaces `pff.c`
with a compact read-only FAT16/FAT32 root-file/sequential-cluster loader.  The
stable Pass205 video path and Pass206 buffered music/SFX path are otherwise
unchanged.  See `docs/PASS210_DISKIO_MICROFAT.md`.


## Pass 211 - one-color 8bpp flash recovery

To get the Pass210 buffered-audio build back under the 60 KiB UZE program
ceiling, all four test cars temporarily share the red 17-frame direct-color
8bpp source set. This removes 13,056 bytes of duplicated car color data while
keeping the stable Pass169/Pass205 compositor and pixel-copy cost unchanged.
See `docs/PASS211_ONE_COLOR_8BPP_FLASH_RECOVERY.md`.
# RCF1 UzeNet lobby release

The foreground edge-pixel, row-address, hot-row and sorted tile-stream builders
now use AVR assembly.
Their C implementations remain available for host tests and diagnostic AVR
builds with `RCP_VM_ASM_BUILDERS=0` (clean before switching this option).
The diagnostic C builders use `-Os` and LTO to fit the application limit; the cycle
probe retains its independent `-O2` references for like-for-like comparisons.
`python3 tools/check_vm_builders_avr.py` compares the C and assembly implementations on AVR
instructions, checks register preservation, and measures cycles with Timer 1.
The raster, ADPCM/UART scanline service and car artwork stay unchanged.
Hot-row validation includes all 375 record bytes, ROM/RAM edge combinations,
the fixed HUD, wrapped addresses and analysis-screen field preservation. The
probe uses the production raster-target finalizer with inert target labels.
Camera publication also uses assembly and leaves interrupts enabled. Its four
scalar writes have the same preparation-window ownership as the row records;
the visible ISR occupies the entire raster and the sprite deadline guard
reserves the commit time. The former interrupt mask could delay blanking HSync
by eight clocks. The AVR probe checks publication values, address wrapping,
register preservation and preservation of both enabled/disabled IRQ states.
The sorted-stream probe compares all row offsets and stream bytes for empty,
full, sparse and malformed cell lists. Background tile copies use sixteen
pixels per loop group, saving 36 cycles per tile over the original four-pixel
loop. The probe compares both loops with unique flash data, destination
canaries and page crossings. `RCP_VM_ASM_BUILDERS=0` also selects the original
copy loop so the diagnostic ROM retains its flash footprint.
The production background pass batches all prefetched tile IDs into one
assembly call. It carries the destination pointer between tiles and inlines
the same sixteen-pixel copy loop, removing per-tile C address calculations
and calls. GUI tiles before the batch retain their cached artwork. The AVR
probe checks 4,096 batches with all 256 source IDs, empty/full pools, byte
comparisons of every tile, untouched prefixes/tails, scratch and ABI checks.
`python3 tools/validate_background_prefetch.py` checks 30,000 map layouts for
both the original C branch and production batch-call arguments.
Sprite mask-to-list conversion also uses assembly: it skips empty mask bytes
and scans occupied bytes with 8-bit shifts. It reuses the existing claim-mask
scratch and publishes the tile list, row starts and overlay bounds together.
The AVR probe compares the original C loop across every single-cell position,
dense/sparse masks, full pools and appended prefixes, including unused-list
canaries, source preservation and register preservation. The diagnostic build
keeps the original inline C path.
Sprite rectangle claiming now also uses assembly. A car touches at most two
bytes of each row mask, so it counts and merges those bytes instead of
building and scanning 32-bit values. It checks capacity before changing any
mask, preserving whole-car allocation and alternating priority. It needs no
additional SRAM, stack saves or interrupt masking. The AVR probe compares
36,000 rectangles and overlap/capacity cases against the original C, including
mask canaries, byte/page crossings and register preservation.
Dust, tire and position-badge pixels also use an assembly span blitter. It
calculates destination rows once per tile band, then walks each packed source
byte across one or two tile columns. Particle slots follow all cars, allowing
the existing car palette buffer to hold the particle palette and badge ink.
The common palette loads once per frame, then each badge changes just its ink;
the next frame reloads the car colours normally. Index zero is transparent,
while black badge-plate pixels remain opaque. No additional SRAM is allocated.
The AVR probe compares 6,144 cases against the retained production C code:
all 64 pixel phases, the eight real frames plus four synthetic patterns,
varying inks and tile placements, all RAM pixels, scratch and ABI checks.
`RCP_BADGE_PRESSURE=1` adds four flashing badges to the race stress fixture;
`RCP_TEST_ROM_DIRECTORY` selects a prior ELF/UZE pair for direct comparisons.
The normal build has no separate world-particle slots. Moving with either
tire on grass or sand now draws animated rear-wheel dust in that car's unused
position-badge slot; an active position flash takes priority. The dust uses
the existing three puff frames and an eight-direction rear offset. Road,
kerb, stopped and slow cars do not emit it. This adds no sprite slots or SRAM.
Legacy slide-particle checks compile only when world-particle slots exist,
removing their unused counters and work from the normal build.
`python3 tools/check_offroad_dust.py` checks terrain, speed, all headings,
animation phases, clipping and badge priority. `RCP_DUST_PROBE=1` finds grass
in the real AVR viewport and verifies the generated puff and its RAM pixels.
Eight-slot sprite footprints use assembly, retaining the C path for other
descriptor layouts and diagnostic builds. The AVR probe compares 8,192 cases
including invisible sprites, HUD exclusions, fine scroll and 9-bit end sums.
Car LZ backreferences copy their guaranteed first three bytes without a
counter check between bytes. Stores remain interleaved with loads so short
overlapping references expand correctly. The format, artwork and scratch
allocation are unchanged; diagnostic builds retain the original decoder.
The AVR probe checks all 17 frames against their uncompressed artwork and
the old decoder, plus references of every valid length/distance, literal-only
input, page-crossing destinations, canaries and ABI preservation.
The normal renderer now allocates compositor tiles from opaque-pixel coverage,
sharing each claimed cell across cars and effects. Generated row bounds are
exact for every current frame/flip/fine-scroll phase; the generator rejects
art for which a row span would include a fully transparent destination cell.
The artwork stays in its original compressed flash format. Coverage, atomic
claims, sparse tile-index lookup and missing-fragment skipping use assembly.
Each accepted car is drawn whole; capacity rejection leaves the shared claim
masks unchanged. Background pixels are copied once per distinct cell and
transparent pixels retain earlier sprites. Coverage uses 24 existing edge
scratch bytes (192..215), dead before edge-cache commit; static SRAM and the
32-tile pool are unchanged. The normal racing HUD still uses flash glyphs.
`RCP_SPRITE_OPACITY=0` selects the previous rectangle renderer; C-only builds
default to that diagnostic path. Eight-pixel copy groups retain most of the
earlier copy-speed improvement while funding the new code within flash.
`tools/build_sprite_opacity.py` runs automatically when the artwork changes.
Its 312-byte table includes one shared silhouette for all four position badges.
`tools/check_opacity_avr.py` checks all car/effect alignments, preserved pixels,
shared cells, atomic rejection, memory canaries, projection and purchases on
AVR instructions. `tools/check_physics_math_avr.py` checks the assembly speed,
slip and angle routines against retained C, including original NES handling.
`RCP_OPACITY_PROBE=1` pairs descriptors with the output of the same real game
preparation call and verifies car pixels. Per-field descriptor/tile-list
samples can straddle different preparations and falsely report missing cars
with sparse allocation; they are not a reliable omission count.
Tire and wall surface probes use `rcp_physics.s` to read the current car's
4x4 cached map window and decode its two surface dictionaries. Cache hits
need no stack or saved registers. Cache misses retain `RcpMapReadU8` and its
existing SPI scheduling; out-of-map positions return wall without a read.
The shared car offsets have C compile-time checks. `RCP_PHYSICS_ASM=0`
retains the C implementation and is the default for C-only renderer builds.
`python3 tools/check_surface_avr.py` compares 120,004 AVR cases with both
the retained C lookup and the uncompressed surface artwork: every tile ID,
quadrant and cache cell, all map tile coordinates, cache-edge misses,
16-bit coordinate boundaries, page-crossing car records, canaries and ABI.
Cached probes use 33% fewer cycles in that isolated comparison; the miss
comparison uses a test reader and does not include real SPI waiting time.
`python3 tools/analyze_sprite_packing.py` evaluates per-piece artwork packing
offline, without changing game assets or the ROM. It exhaustively searches
fixed offsets for the four 8x8 pieces of every source frame, then checks all
64 orientations and 64 scroll phases with shared destination tiles and
transparent compositing. `build/sprite-packing/analysis.json` compares the
current rectangle, packed pieces, whole-frame cropping and exact opaque-cell
coverage. The accompanying packed-art binaries are unlinked prototypes; the
game uses opacity-aware claims instead. Flash estimates
include recompressed art and offsets, but exclude new renderer code; tile
capacity projections are not measured frame rates or flicker results.
`RCP_UPDATE_TRACE=1` observes the race-clock writes with the filtered emulator
staged by `tools/stage_frame_profiler.py`; select it using `RCP_TEST_EMULATOR`.
`tools/analyze_update_intervals.py` reports the actual cycle gaps and foreground
work. Per-field counter samples can report two/zero updates when a write moves
across the sampling boundary, so those counts alone do not prove a lost frame.
Analysis/results redraws initialize cards, numbers and names only when the
page changes. Fine-scroll steps update the two checker seams and edge cache;
tile steps write just 187 background bytes. This replaces 800 SPI bytes read
and 800 written on every update, avoiding a stale left-tile cache during the
coarse transition. `python3 tools/check_results_scroll.py` checks frozen
foreground, all checker phases, wraps and traffic. The optional AVR fixture
flags `RCP_HUD_SCROLL_PROBE=1` and `RCP_RESULTS_SCROLL_PROBE=1` check camera
phases and intermediate rendered checker frames.

Copy the complete **RCPROAM.UZE** to the SD root, retaining that filename.
Choose LOCAL or UZENET. Online races always have four cars with CPU drivers
in unused seats. One player can start; up to four humans can participate.
The UZENET lobby waits until the host presses **START - OTHERS LATE JOIN**;
**B BACK** cancels. Missing-module handshakes and unanswered connection requests
retry automatically, with a one-second module reset between attempts.
Joiners during a race wait until all current humans reach intermission, then
take a CPU's seat, upgrades, credits and championship points at the next setup.
The host selects the event and advances between races.
Every new event clears all upgrades and scores, starting each car with 2
spending points for either a single race or a Grand Prix. Grand Prix earnings
and upgrades carry between its three races; quitting clears that progress.

Online intermission shows driver names (six uppercase characters) beside the
four cars. SELECT switches between names and race analysis. A/START/B opens
Continue / Quit; A/START confirms the cursor choice and B returns to results.
Only the host can Continue after everyone finishes. Quit leaves the session.

Requires the updated profile-8 module firmware/Room server. Browser emulation
embeds the matching firmware. Hardware UART remains 57600 baud. This release
has native protocol and AVR emulator validation; physical hardware remains
untested. Build 19 adds opt-in recovery during a race: CPU control, a 15-second
reserved seat, a 3–2–1 return countdown and replacement host election. The
replacement remains host when the original returns as a driver. Matching Room,
module and browser updates are required; see
[`RECONNECT_PROPOSAL.md`](../../custom-firmware/RECONNECT_PROPOSAL.md) for the
protocol, tests and same-running-game limitations. Setup disconnects still end
the room safely.

Build 12 updates only the two title cursor cells when moving between LOCAL
and UZENET. Guests display WAITING FOR HOST while the host selects the event.
The accompanying shared module update retains future-round snapshot records
until the Room roster catches up. This prevents lost GP configuration when a
peer packet arrives before the round notification. Physical modules need the
matching application-only firmware bundle; a ROM update alone cannot repair
packet handling in an older module. Other networking profiles are unchanged.

Car sprites claim the shared 32 RAM tiles before position badges and effects,
in both alternating priority phases. Badges use leftover space and cannot
evict cars. Opacity-aware allocation reduces the average car footprint from
8.27 to 6.00 tiles over all orientations and fine-scroll phases. Four cars
can still require 36 tiles in the worst case, and deadline guards can omit
whole sprites. This reduces flicker without guaranteeing every sprite in
every arrangement. Physical hardware remains untested.

