# ArduSoccer for Uzebox

A port of James Howard's five-a-side ArduSoccer, preserving its original
footballer sprites, five-a-side match rules, and scrolling pitch. The Uzebox
version shows a **136 × 80 colour** view, 6.25% wider and 25% taller than the original, with a
30 FPS gameplay target. A separate **224 × 7** ROM-tile strip above it shows
the score, timer, and network seat, leaving all 80 bitmap rows for gameplay.
The strip uses 28 columns of 8×8 ROM tiles and skips the font’s blank eighth
row. The local renderer uses green striped grass, white
pitch markings, white and red kits, and black outlines. It needs no SPI RAM.

## Repository build

This directory builds independently of a parent Uzebox checkout. Install GNU
Make, Python 3, AVR GCC/G++, avr-libc, binutils-avr and a host C++ compiler.
`make` uses GNUmakefile to select the included exact kernel subset and build
packrom. The release is included at `dist/ArduSoccer.uze`; `make clean && make`
reproduces it. `verification/` retains checks and corresponding-source proof.

## Download and deployment

Build with `make`, then copy **only `dist/ArduSoccer.uze`** to the SD card.
Every console must use that same ROM. The program contains all graphics and
sounds in flash. `packrom` uses `dependency=` to append the build manifest and
pad the program area to 60 KiB. The result is one 61,968-byte `.uze`;
intermediate `.hex`, `.dat`, and properties files are build inputs only.
No separate runtime data files or SPI RAM are required.

## Sampled sound

Build 7 replaces all eight synthesizer effects with **2-bit ADPCM**: kick,
power kick, bounce, slide, whistle, goal, win, and loss. A separate crowd
channel cheers on goals and wins while the main effect continues. Build 8 uses
a real CC0 football-crowd recording, looped for three seconds after a goal and
four after a win, with a fade over the final half-second. Short
effects cannot cut off a whistle or goal cue. The sound option mutes both
channels and discards queued sounds.

The main channel runs at approximately 7,867 samples/second and the crowd at
3,933. Both stream directly from internal flash; there is no PCM frame buffer,
SD access, SPI RAM, or runtime synthesizer. The compressed bank occupies
2,966 stored bytes and its exact precedent-scaling transition table occupies 720.
Goal and victory share their F/A/C fanfare phrase; the goal adds its C-note
pickup. Both entry points start at a neutral decoder state.
Sound requests are queued atomically; the VSYNC callback captures controllers
before committing new voices. Playback retains the original 172-cycle HSync
mixer slot, sync edges, and 28-cycle UART service slot.
The startup code preserves the inherited PWM level and ramps it gently to the
silent midpoint before enabling video interrupts. Voice state starts empty;
the I/O setup then preserves midpoint instead of jumping from zero at the
first audio interrupt. The shared SDK is unchanged; the build applies this
startup hook to a local copy of the kernel core.

The application uses **61,420 of 61,440 flash bytes**, leaving **20 bytes**
before the bootloader reserve. Static SRAM is **3,704 bytes**. The default
remains 136×80. All consoles need the same build 14 ROM.
Shared sprite masks and kit planes, unused large-font glyph removal, and the
shared fanfare phrase make room for the gameplay additions without a RAM asset
cache. The retained artwork is checked pixel-for-pixel against the original.

`python3 tools/generate_audio.py` regenerates the deterministic bank and an
optional `build/audio/sfx-preview.wav`. Its order is kick, power kick, bounce,
slide, whistle, goal, win, loss, crowd. Source details are in
[data/audio/README.md](data/audio/README.md). Preview WAVs are development
outputs; only the `.uze` goes on the SD card.

Menu and results text stays inside an eight-pixel horizontal margin. Team names
sit above the centered results score, including two- and three-digit scores;
player/status rows and the condensed button legend have separate space. For
multiplayer results, `B:PLAY` starts the rematch vote and `X:SWAP` changes sides.

## Controls

- D-pad: move the selected footballer.
- A: directional pass when in possession; switch footballers otherwise,
  except when preparing a first-touch pass near a loose ball.
- B: shoot when in possession; tackle otherwise. With charged shots enabled,
  hold B to build power, then release B to shoot. Quick shots remain the default.
- X: through ball into space ahead of the intended receiver.
- Y: lofted pass over nearby players.
- Hold L: show **A/B/X/Y** above the four teammates, including the goalkeeper.
  While holding L, press the shown face button to pass to that exact teammate.
  Offscreen recipients get their letter at the screen edge. Mapping follows
  roster order, skipping the current ball holder, and stays stable during possession.
- R: switch footballers when out of possession. On results, L or R toggles statistics.
- Start: pause/resume the match for every player together.
- Menu: D-pad to select, B to confirm, A to go back.
- Start + Select on controller 1: leave a match or cancel connection setup.
- After a connection error, release the buttons and press A or B to return.

`PLAY MATCH` plays against the computer. `TWO CONTROLLERS` opens a local ready
lobby for both controllers. White/red assignments are shown in the lobby.

## Build 9 gameplay improvements

Assisted passes lead walking receivers. Through balls extend that lead and
travel faster along the ground; lofted passes use a higher arc. With pass
assistance disabled, A/X/Y kick in the chosen direction. L+A/B/X/Y always
keeps its exact-teammate icon meaning, including the goalkeeper.

Near a loose ball, pressing a face button can queue a first-touch action for
the next two confirmed gameplay ticks (about 67 ms at 30 FPS). It executes on
receiving the ball and expires if reception comes too late. Buffered shots
are quick shots; normal possession still supports charged B shots. Each human
seat has its own queue, anchored to its selected footballer. R cancels that
seat's queued action when switching, and pause or a new match clears queues.
This does not add a wait before ordinary actions or change network input timing.

Switching uses the ball's near-future position and favors goal-side defenders.
It excludes the other human's footballer and unavailable players. AI teammates
share one pressing role and a separate covering role; off-ball support runs
offer diagonal outlets while maintaining space around human teammates.
Keepers anticipate angled shots, react more quickly on hard difficulty, recover
nearby loose rebounds, and can reach higher balls during a dive.

An airborne loose ball gets a hollow landing diamond on the pitch. Its estimate
updates with the current trajectory; a post or wall bounce can change it. The
ball is drawn above kits so it remains visible in crowded play, with human
badges retaining priority.

## Build 10 readability and pass-and-move

The HUD labels both teams with an attacking arrow: `W` for white and `R` for
red. The arrows reverse at halftime and remain correct after a rematch side
swap. A small outlined underline at the ball carrier's feet distinguishes
possession from the numbered human-selection badges. A queued first-touch
action underlines that seat's badge until the action executes or expires.
The full shot-power bar blinks when charge reaches its maximum.

At a ready set piece, three dots indicate the direction of the held D-pad,
or the kicker's facing direction if no direction is held. The cue appears
after the restart delay, and hides while L's exact-recipient icons are shown.
Pass assistance still marks its intended recipient separately.

A successful outfield pass starts a one-second forward return run for the
passer whenever that footballer is AI controlled. Human movement always takes
priority; once control transfers to the receiver, the passer can offer a
one-two return. Goalkeepers stay in position. A turnover, stoppage, pause or
new match cancels the run; another pass from that team replaces it. The two
teams each retain only a runner byte and a countdown byte, advanced on
confirmed simulation ticks.

The football has a seven-pixel dark outline, contrasting white panels and a
compact ground shadow. The ball stays above kits and possession/aim markers;
human badges retain priority.

Keeping one compact text-rendering path instead of expanded copies makes room
for these additions. Compared with build 9, the application uses 318 fewer
flash bytes and four more static RAM bytes, with no extra input traffic.

## Build 11 spherical checker animation

The ball's checker texture is projected onto a sphere offline and rendered at
an 8×8 grid of X/Y orientations. Sixty-four poses share 32 unique masks.
Build 12 crops their three always-empty rows: five bytes per mask plus the
64-byte lookup table, or 224 ROM bytes for all checker poses. Every retained
pixel matches build 11, saving 96 asset bytes.
The outline, highlight and shadow keep the same small, readable footprint.

Two angle bytes track actual fixed-point ball travel on each confirmed gameplay
tick. Horizontal movement rolls around Y, vertical movement rolls around X,
and diagonal travel advances both. Reversing direction reverses the phase;
subpixel travel accumulates before selecting the next pose. A full rotation
corresponds to 32 pitch pixels. The pose is retained at rest or during pause,
and camera scrolling does not affect it. Both loose-ball flight and dribbling
contribute travel. Restart teleports are excluded because their repositioning
happens after the movement sample. This is cosmetic rotation; match physics
and input traffic use the same rules.

Runtime rendering selects a pre-rendered mask with integer shifts and one ROM
lookup. Projection, trigonometry and supersampling are confined to the Python
asset generator. The two angle bytes are included in the static RAM total. `python3 tools/ball_spin_preview.py` writes
an optional enlarged four-axis GIF; Pillow is needed only for that preview.
Deploy only the `.uze`, which contains every orientation.

## Build 12 passing, ball feedback and HUD

Assisted passes penalize a receiver who has an active opponent within roughly
24 pitch pixels, preferring an open teammate within the same aiming sector.
Fallen or stunned opponents do not count as markers. Exact L+A/B/X/Y icon
passes keep their explicit recipient, and unassisted human passes keep their
chosen direction. Computer players also benefit from the receiver scoring.

Fast loose balls get a short outlined white trail. Its placement follows the
screen-space trajectory, including vertical flight, while the main ball stays
above it. Slow or held balls have no trail. This uses existing velocity state.

Y lofted passes use reverse spin at half the normal rolling rate while in
flight and on lively rebounds. One flag byte distinguishes this from ordinary
rolling. Settling, possession, another kick, or a match reset clears the flag.
The flight path and pass strength are unchanged.

The ROM HUD shows `CK`, `TI` or `GK` during a corner, throw or goal kick,
including its pending restart delay. The timer blinks during the final ten
seconds of each half while the match is playing; stoppage displays stay steady.
If confirmed multiplayer input stalls for about 200 ms, a small `!` appears
between the seat and red-team direction indicator. A successful input commit
clears it. The warning writes one HUD tile without waiting for video or
redrawing the pitch, so UART servicing continues promptly.

These additions use one more static RAM byte than build 11. All graphics and
state remain inside the single `.uze`; there are no new runtime SD files.

## Build 13 shared celebration skip and own goals

After a goal, press B once to vote for an early kickoff. Every human seat must
confirm: one player in solo, both controllers or cable peers in two-player play,
and all four consoles online. Votes use confirmed inputs and remain set for
that goal, so pressing B again does not cancel them. A B button held from the
shot does not count; release and press again. The celebration lasts at least
one second. Without unanimity, the original five-second automatic restart
remains available. The match clock stays frozen and the conceding side takes
the kickoff; the score and network frame sequence are preserved.

The HUD shows `Bn:N` during the celebration: for example, `B2:4` means two of
four players have confirmed. `OG` appears in the restart-label area when the
known last ball owner belongs to the conceding side. Normal goals and goals
with no known last owner do not receive that label. Votes clear at kickoff,
on each new goal and on a new match. Pause holds the celebration and its votes.

The vote bits reuse the existing ready mask, and own-goal detection reuses
existing scoring credit, so no additional static RAM is needed. Compact ball
and shadow drawing helpers make room while retaining the fast radar path.
Compared with build 12, these additions use 34 net application flash bytes.

## Build 14 match statistics

At full time, press **L or R** to toggle between the ready/rematch results and
team statistics. Any human seat can change the shared page; the existing B
rematch vote, X side swap, and A menu controls remain available on both pages.
The score and selected team names appear above both teams' columns.

- **SHOTS:** successful shoot actions, including charged and first-touch shots.
- **ON TARGET:** those shots that score for the shooting team or are caught by
  the opposing goalkeeper in that keeper's penalty box. A blocked shot or a
  pass into the net is not counted as a shot on target; own goals are excluded.
- **PASSES:** successful A, X, Y, and exact-icon pass attempts, including AI passes.
- **COMPLETED:** the next recipient is a different player on the passing team.
  Interceptions, self-recovery and a stoppage end the attempt. Reception counts
  before an immediate first-touch kick; a repeated reception cannot count twice.
- **POSS PCT:** percentage of controlled live-ball ticks. Loose-ball time,
  stoppages, celebrations, pause and network waits are excluded. Empty matches
  show 0/0; otherwise both displayed percentages add to 100.

Event counters saturate at 255. Two 16-bit possession counters cover the full
maximum-length match. Statistics persist through halftime, full time, page
changes, side-swap votes and the rematch lobby, then clear when the next match
starts. They use confirmed gameplay state in all four multiplayer modes.

The additional state uses 13 SRAM bytes. Cached ROM minimap pitch markings and
compact drawing helpers recover flash while preserving every border/dash pixel,
the 60 Hz checkerboard presentation, artwork, audio and 136×80 framebuffer.
The application grows by only 30 bytes compared with build 13.

## Match options, lobby, and rematches

`OPTIONS` offers 1/2/3/5-minute halves, normal/hard AI, quick/charged shots,
directional pass assistance, four preset names for each team, sound, and
solid/blended radar. Radar style and sound are local preferences.
Use B or Left/Right to change an item. `BACK AND SAVE` (or A) saves the
preferences in a standard 32-byte Uzebox EEPROM game block, without formatting
EEPROM or rewriting other game blocks. A full EEPROM is reported as a save
error. Saved settings are loaded at boot.

After all consoles connect, the lobby shows seats, team names, local-seat
identity, and each player's ready state. Player 1 uses Up/Down and Left/Right
to adjust half length, difficulty, or teams. X cycles balanced team assignments.
B toggles your ready state. Changing a rule or team assignment clears readiness;
all players must be ready for the shared three-second kickoff countdown.
Player 1's saved shot/pass settings and names are also shared with the room.
Lobby adjustments apply to that session; use Options to change saved defaults.

After full time, the results screen keeps the score and offers a rematch vote.
All players press B to return to the ready lobby. X swaps white/red sides
while preserving partnerships, and A returns everyone to the menu. Network
frame sequencing continues through results, lobby, and rematches.

Start pauses or resumes from any controller using confirmed shared inputs;
players, ball, and match clock freeze. A leaves a paused match. Start+Select
remains a local emergency exit/cancel action.

## Player visibility

Directional pass assistance marks the current likely receiver. The camera
anticipates ball movement and gently includes nearby controlled players while
keeping its focus around the ball. Charged shots show a small power bar.


The bottom-right radar shows the full pitch: white-team footballers use square
markers, red-team footballers use small red dots, selected footballers pulse,
and the ball uses a cross. It is available in single-player and multiplayer.

`RADAR:BLEND` is the default. The radar occupies a separate 24×30 two-plane
layer. Its black paper alternates complementary checkerboards at 60 Hz over
the untouched match bitmap; coloured markers and the border stay opaque.
The match and radar positions update at 30 Hz, while the transparency phase
changes every video field. `RADAR:SOLID` restores the opaque panel. The
perceived blending/flicker depends on the display; a static phase or averaged
preview cannot establish how a particular television will look.

Every human-controlled footballer has a numbered badge drawn above the other
sprites. On a networked console, your badge is highlighted; the HUD also shows
your seat. When a selected footballer leaves the view, its number and a direction
arrow move to an edge. All four seats have separate edge lanes, so teammates'
indicators remain readable even when several players are offscreen together.

## UzeLink cable

Connect two consoles with a UzeLink UART cable. Select `MULTIPLAYER`, then
`UZELINK HOST` on one and `UZELINK JOIN` on the other. The host controls the
white team and the joining console controls the red team. Both use their
first controller. The HUD shows the local player number.

This uses the same 9600-baud UART framing, seed exchange, synchronization,
READY barrier, buffered inputs, and retries used by the nearby COTD-family
ports. PD3 holds an installed ESP8266 in reset during cable play. Both
consoles simulate canonical white/black input slots, so their game state
stays identical. A cable timeout returns a connection error; a voluntary quit
uses an acknowledged abort.

## Four-player Uzenet

On four consoles, select `MULTIPLAYER` → `UZENET FOUR PLAYER`.
Each console contributes its first controller. The room waits for all four
players before opening the ready lobby. Seats 1 and 3 play white and seats 2
and 4 play red by default; Player 1 can change assignments before kickoff.
Each teammate controls a separate footballer and can switch independently;
numbered selection markers identify them, and the HUD shows your local seat.
The rest of each five-a-side team remains under AI control. Manual switches
prioritize nearby visible outfield players and exclude the other human's
selected footballer. Going offscreen no longer forces a switch; indicators help
you return. Possession transfers preserve a teammate's existing player selection.

Uzenet uses the UART-v4 full-duplex input stream, with explicit frame numbers,
independent uploads and confirmed remote input events. An upload does not wait
for the previous frame's remote inputs. The AVR retains immutable local samples
until the ESP acknowledges storage, retries missing uploads, and commits only
fully confirmed four-seat frames. Capture is paced at 30 Hz from the latest
60 Hz controller latch, with a two-frame horizon and two neutral startup frames.
There is no prediction. Input uploads precede simulation/rendering and have
priority over diagnostics. Long network stalls can still pause play.

This requires firmware implementing `INPUT_STREAM` version 1. An incompatible
endpoint reports a module error; every console must use the same new ROM.

The port uses the shared Uzenet UART-v4 protocol at 57600 baud, with PA7 wired
to ESP GPIO0 for flow control and PD3 for reset. Use a provisioned ESP8266
with saved Wi-Fi/server settings and authenticated Room access, or a compatible
CUzeBox Uzenet endpoint. A cold module at its saved 9600-baud setting falls
back to COTD's temporary `AT+UART_CUR` bootstrap; saved provisioning is preserved.

This is a fixed four-seat match. Simulation advances only on complete confirmed
input frames; retries retain the original sampled input. Disconnects end the
match. A waiting-for-network badge appears if confirmed input stalls; timeout
and connection errors are reported separately. The default rules are two-minute
halves at difficulty hard, with quick shots and directional pass assistance.
A generated
compatibility hash separates different source builds into different rooms.
The original Arduboy browser serial relay is not used by this port.

## Building and checking

The build needs GNU Make, Python 3, the AVR GCC/G++ toolchain, the included
Uzebox kernel subset and packrom with dependency and UzeLink metadata support. There is no Arduino library dependency for the Uzebox build.

```sh
make -j4
make test
```

`KERNEL_DIR` and `PACKROM` can be overridden on the make command line.
`make SOCCER_UART_BAUD=115200` enables the optional faster UART and adjusts
flow-control reserves and the temporary AT bootstrap. Its room compatibility
hash differs from the default 57600 build. Both ESP and AVR must use the same
rate. The distributed build stays at 57600 pending physical hardware validation.
The 115200 option has been tested with four emulated consoles.

`make test` checks ROM padding, appended data, CRC, networking metadata, and
the actual streaming adapter across four seats and 1,280 consumed input frames,
including dropped uploads/events, immutable duplicate retries, held remote
inputs, invalid rosters, timeouts, backend errors, and cancellation. It also checks
190,080 clipped bitmap/rectangle/colour-sprite cases against a per-pixel reference with guarded
SRAM. The host-side tests need a C and C++ compiler.

Optional integration checks run the actual AVR ROM in a local CUzeBox source
checkout:

```sh
CUZEBOX_ROOT=/path/to/cuzebox-ex python3 tests/emulator_smoke.py
CUZEBOX_ROOT=/path/to/cuzebox-ex python3 tests/test_features.py
CUZEBOX_ROOT=/path/to/cuzebox-ex python3 tests/test_stats.py
CUZEBOX_ROOT=/path/to/cuzebox-ex python3 tests/test_tactics.py
CUZEBOX_ROOT=/path/to/cuzebox-ex python3 tests/test_audio.py
CUZEBOX_ROOT=/path/to/cuzebox-ex UZENET_ROOT=/path/to/uzenet-main python3 tests/test_online.py
# Also force all eleven people into the visible region on every console:
CUZEBOX_ROOT=/path/to/cuzebox-ex UZENET_ROOT=/path/to/uzenet-main python3 tests/test_online.py --stress
```

The first checks single-player, match restart, a dense eleven-person rendering
scene, sprites clipped at display edges, four offscreen indicators, and two
consoles connected by raw UART pipes.
It checks emitted colour pixels against both framebuffer planes, compares the
actual AVR assembly compositors with an independent per-pixel oracle, rejects
painting that overruns into active scanout, and measures frame pacing, frame
work time, and the lowest observed stack pointer. It checks both 60 Hz radar
phases, including consecutive fields using the same 30 Hz bitmap/layer.
`SOCCER_PROFILE=1` also prints
foreground rendering costs by function.
The feature fixture drives the actual AVR code to check all four icon passes,
charged-shot hold/release, controller editing and EEPROM persistence across a
reset, and results/rematch/countdown behavior. Its layout audit checks every rendered
text pixel against eight-pixel side margins and checks for overlapping text
across titles, menus, lobbies, all team-name pairs, and one-, two-, and
three-digit scores. Synthetic test scenes are written
to emulator SRAM; the deployed ROM is unchanged.
The audio fixture exercises the real AVR playback API and every mixer path,
compares PWM samples and voice state with an independent execution oracle,
checks exact sync edges and cycle counts, tests priorities and mute, verifies
exact loop closure and three-/four-second crowd lifetimes with fade, and tests
startup from zero, midpoint, and an inherited PWM value with stale voice RAM. It
exhaustively checks all 195 reachable precedent states against the minimized
90-state table. It exports an optional recording of actual AVR PWM output to
`build/audio/avr-pwm.wav`.
The statistics fixture checks 57 native AVR scenarios covering attempts,
completions, interceptions, first-touch attribution, both teams and halves,
keeper saves and own goals, saturation, controlled possession and stoppages,
reset and results preservation, and fresh L/R input from all four seats. The
layout audit also verifies all 48 statistics layouts, numeric values and
zero/unequal/full possession. The four-console test opens the shared results
statistics page through actual network inputs and compares all counters.
The tactics fixture invokes the shipped AVR methods to verify lead/through/loft
velocities, L-button priority, first-touch execution/expiry and seat isolation,
predictive switching, teammate exclusion, separate pressing/cover roles,
support positions, keeper reaction/trajectory/rebound/airborne saves, and the
landing marker and ball visibility. Its 194 native scenarios and 16 complete-tick spin scenarios also verify both
HUD attack arrows across halftime, carrier and queued-action cues, charge
blinking, set-piece input/delay/modifier handling, rolling and stationary ball
panels, and pass-run start/expiry/turnover/keeper exclusion/human priority and
actual AI movement on both teams and halves, all 64 sphere orientations,
eight-direction/reversed rolling, subpixel accumulation, phase wrap, and real
loose/owned/airborne/paused/camera-only simulation ticks. New cases check marked
receivers versus explicit/unassisted passes, loft backspin and resets, both
halves' timer blink thresholds, active/pending restart labels, fast/slow/held/
clipped flight trails, and bounded HUD-warning/recovery calls that preserve the
bitmap. Goal cases additionally check fresh versus held B, unanimous and
repeated votes, minimum/fallback timing, both scoring sides, normal/own/unknown
last touches, vote counts and reset behavior. Simulation hashes also include
both teams' run state and queued actions, which are advanced only by confirmed gameplay ticks.
The dense online test also keeps the crowd looping during gameplay.
The cable fixture shares a video-field clock between its two emulators, keeping
host process scheduling from running one UART several fields ahead of its peer;
AVR instruction timing and serialized UART frame timing are retained.
The cable loss tests deliberately discard two complete READY acknowledgements
from either endpoint and require both consoles to reach matching gameplay.
The runtime keeps acknowledging a peer's READY retries after its own barrier
completes, so a lost acknowledgement cannot strand the other console in the lobby.
The online fixture starts a temporary localhost TLS/UDP Room with temporary test
certificates and runs four consoles with different controls. A shared video
clock keeps host process scheduling from creating artificial console-clock
drift; UART serialization and the localhost TLS/UDP transport still run in
the integration path. Both the cable and online fixtures inject a shared
own-goal celebration and drive staggered fresh votes through actual controller
sampling and transport. They require a unanimous early restart, a frozen clock,
the correct conceding-side kickoff, preserved scores, cleared votes and visible
OG/vote feedback. It compares game
state hashes at the same simulation tick, checks separate player selections,
and checks bitmap/HUD pixel timing, steady two-field frame cadence, and AVR's
zero register. It also verifies host settings,
16-bit button inputs, synchronized pause, and a complete rematch with swapped
sides. Host-only probes report median, p95, and worst time from the controller
latch through capture, UART queuing, ESP receipt, UDP submission, confirmation,
and application. These probes instrument private copies of the emulator/SDK;
the deployed ROM has only zero-cost code labels. It contacts no public server.
These checks require a compatible CUzeBox/Uzenet source checkout and a C
compiler; the online test also needs OpenSSL development libraries and permission
to bind localhost sockets. Integration results are emulator evidence; physical
UzeLink/ESP8266 hardware and public-server access still need testing.

Current emulator measurements are approximately 30 FPS in single-player and
the dense eleven-person rendering scene. The dense scene takes about 33.3 ms
for the busiest measured update/wait/render cycle; painting fits in about 5.7 ms of
the 6.0 ms blank interval. At least 260 bytes separate the observed stack from
static data across the current local and four-console scenarios. Static SRAM use is 3,704 bytes, including one
2,720-byte two-plane match framebuffer and a 186-byte radar layer (180 pixel
bytes plus six blank prefetch bytes). Network latency can reduce the rate of
confirmed gameplay frames; paired cable tests with the shared field clock
observed 30.03 FPS, and the four-console localhost Uzenet rematch observed
30.03 FPS, with zero missed simulation and display deadlines in normal and dense eleven-person
four-console rematches. All
four consoles reached matching hashes through the first
match and rematch, with no compositor, raster, zero-register, or tearing errors.
These are measured scenarios rather than an
exhaustive hardware performance guarantee.
The artificial local clipping, visibility, and dense fixtures can alternate
one- and three-field frame intervals while averaging about 30 FPS. The normal
and dense four-console Uzenet rematches retained a steady two-field cadence
with the ADPCM mixer, with zero missed simulation or display deadlines.

Instrumented four-console localhost measurements (representative client):

Historical baud comparison before build 10 (the current release rechecks the
57600 default; 115200 remains an optional source build):

| UART baud | Capture → UDP median | p95 | Worst | Controller latch → application |
| --- | --- | --- | --- | --- |
| 57600 (default) | 3.20 ms | 3.65 ms | 3.89 ms | 66.7 ms median |
| 115200 (optional) | 1.89 ms | 2.34 ms | 2.49 ms | 66.7 ms median |

Capture → UART queue was about 0.06 ms. Both rates retained 30.03 FPS in their
four-console rematch tests. The default also passed the dense eleven-person
four-console scene with zero missed deadlines, pixel errors, or tearing.
These figures start from the sampled controller latch; a physical button press
can precede that latch by up to a controller polling interval. They are
localhost emulator measurements, not physical Wi-Fi latency figures.

`python3 tools/radar_preview.py` exports both checkerboard phases and their
average from the native fixture's last captured state. Its GIF is an approximate
phase preview (GIF duration is quantized); the TV's actual 60 Hz presentation
requires hardware inspection.

The original Arduboy/Windows sources and assets remain in `Soccer/`, `Windows/`,
and `Assets/`. The Uzebox platform, menu, and transports are in `Uzebox/`.

---

# ArduSoccer

![Demo](Assets/demo.gif)

ArduSoccer is a 5-a-side soccer game for the [Arduboy](https://www.arduboy.com). You can play against a computer opponent, or if you have 2 Arduboys you can play multiplayer.

Download the latest package from the [releases page](https://github.com/jhhoward/ArduSoccer/releases). You can also [play in your browser using the Ardens emulator](https://tiberiusbrown.github.io/Ardens/player.html?blah=https://raw.githubusercontent.com/jhhoward/ArduSoccer/refs/heads/master/Package/ArduSoccer.hex)

## Controls
When your player has the ball:
* A: Pass to another player
* B: Shoot in the direction the player is facing

When your player doesn't have the ball:
* A: Select a different player
* B: Tackle

## Multiplayer instructions
To play ArduSoccer in multiplayer mode you will need two Arduboys with the game installed and a computer to connect them to. You can use the computer to act as a bridge to help the two Arduboys communicate.

* Connect the Arduboys to your computer's USB ports and switch them on
* On your computer's browser go to https://jhhoward.github.io/SerialRelay/
* In the Arduboy Serial Relay web app, use the 'Connect Player A' and 'Connect Player B' and select your connected Arduboys
* On both Arduboys choose 'Multiplayer' from the menu
* If everything is set up correctly, the match will start!

## Build instructions
To compile from source you will need the [Arduboy2 library](https://github.com/MLXXXp/Arduboy2) and the [ArduboyTones library](https://github.com/MLXXXp/ArduboyTones) as well as the Arduino IDE


