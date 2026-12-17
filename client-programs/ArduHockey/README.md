# ArduHockey for Uzebox

An arcade hockey adaptation of the completed ArduSoccer build 14, based on
James Howard's original game and pixel artwork. Development is isolated in
ArduHockey; the soccer project and its published ROM are unchanged.

The 136x80, 2bpp renderer projects a 320x128 horizontal rink, with upright
skaters, skate blades, sticks, a white-rimmed black puck, goal nets, rink lines,
faceoff circles and a pale ice background. The separate 224x7 ROM-tile HUD,
60Hz checkerboard minimap and 30Hz gameplay architecture are retained.
Internally the established deterministic coordinate system is retained; its
long axis is projected horizontally and rink depth is compressed 2:1.

Four skaters and a goalie per side play three periods. Boards rebound loose
pucks, ground friction is reduced, skating accelerates and coasts on release,
and shots travel low. Goals and period breaks lead to a neutral centre faceoff:
the puck starts unowned and play opens automatically after two seconds.
Teams reverse ends between periods. This is arcade hockey with icing, delayed offside and timed minor penalties.
Roster substitutions and overtime remain outside this version; ties are draws.

- D-pad: skate in screen directions.
- A: pass / switch skaters. X: lead pass. Y: saucer pass.
- B: shoot / body check. Optional charged shots fire on release.
- Hold L with A/B/X/Y: exact icon pass to one of four teammates.
- R: switch skaters. Start: shared pause. Start+Select: local exit.
- At results, L/R switches between ready votes and team statistics.
- After a goal, fresh B from every human skips the remaining celebration
  after a one-second minimum; the five-second automatic fallback remains.

Solo AI, two local controllers, two UzeLink consoles and four-player Uzenet
(two humans per team) retain the soccer port's confirmed-input transport.
The independent identity is ARDUHOC1, build 2; settings use EEPROM ID 0x484b.
It cannot join a soccer session or overwrite soccer's saved preferences.
Online requires the same UART-v4 INPUT_STREAM v1 firmware at 57600 baud.
Release: https://uzenet.us/downloads/arduhockey-build2/
Source: https://github.com/weber21w/uzenet-main/tree/main/client-programs/ArduHockey

Two flash-streamed 2-bit ADPCM channels retain whistles, fanfares and the CC0
recorded crowd. Short hard stick/rubber transients replace the kick and bounce
samples; a scrape covers checks. All synthesis happens offline in the asset
builder. The runtime has no synthesizer, PCM buffer or external audio files.
Crowd loops for three seconds on goals and four on wins, with a fade.
See data/audio/README.md for original sound attribution.

Build independently with `make`: GNUmakefile selects the included exact
Uzebox kernel subset and builds the included packrom. Install GNU Make,
Python 3, AVR GCC/G++, avr-libc, binutils-avr and a host C++ compiler.
The original Makefile and hashed runtime sources retain the tested identity. Copy **only
`dist/ArduHockey.uze`** to SD; all consoles must use this exact file. Its padded
60KiB application slot contains every asset and a concatenated dependency
manifest. No separate runtime SD files or SPI RAM are needed.

Checks: `make test`, `python3 tests/test_rules.py` (76 native rule scenarios), `python3 tests/test_stats.py` (77 native hockey/statistics
scenarios), `python3 tests/test_features.py`, `python3 tests/test_audio.py`,
`python3 tests/emulator_smoke.py`, and `python3 tests/test_online.py` with or
without `--stress`. Native emulator checks need the adjacent CUzeBox checkout;
the online fixture also needs Uzenet sources, OpenSSL and localhost sockets.
The original soccer-only tactics/asset/spin preview fixtures are retained for
reference; their soccer expectations are superseded by the hockey fixtures.
Validation logs and measurements are in verification/.

## Build 2 rules

Icing uses a no-touch whistle: an untouched puck sent forward from behind
centre across the opposing goal line brings a faceoff at a defensive-zone dot.
Any reception cancels the pending icing, a goal is allowed, and a high puck
sailing over the net still counts as icing. A team that is short-handed when
it releases the puck may clear it without icing. This arcade implementation
does not judge hybrid races or whether a defender could have played the puck.

Delayed offside detects attacking-zone entry with another attacking skater
already beyond the blue line. `OS` warns while the puck is loose. All attackers
can tag up beyond the blue line, or the puck can leave the zone, to clear it.
An attacking touch (including a first-touch shot) or goal while offside brings
a neutral-zone faceoff. The existing carrier is exempt on a controlled entry;
receiving a pass inside the zone does not create that exemption. AI support
waits outside the zone before the puck and retreats to tag up when needed.

B remains a legal body check on the puck carrier. Checking an opponent without
the puck, or a goalkeeper holding it, draws an interference minor. The offender
is removed from play for two minutes of live game clock. Up to two minors can
run per team, leaving a minimum of two skaters plus goalie; further illegal
checks at that limit still bring a whistle without another player exclusion.
Goalkeepers are not sent off. This version has no major/misconduct or queued
third-penalty system.

Penalty time freezes during faceoffs, goals, intermissions and shared pause.
It carries between periods and clears on a new match. A power-play goal ends
the earliest expiring opposing minor; an even-strength or short-handed goal
does not. Penalized players cannot move, receive passes, appear as icon-pass
targets or retain a human selection. Human control switches to an eligible
skater, retrying if the remaining skaters are temporarily stunned.

The HUD shows `IC`, `OS` or `MN` for rule stoppages. W/R attack arrows become
active-skater counts when that team is penalized. `W120` or `R039` shows the
team and seconds left on the earliest expiring minor; goal-vote feedback takes
priority during celebrations. Faceoff dots and attacking arrows match the
horizontal projection. Whistles, messages, timers and exclusions use confirmed
simulation state on every console.

The NHL rulebook informs the base rules; the arcade differences above are
intentional: https://media.nhl.com/site/asset/public/ext/2025-26/2025-26Rules.pdf

Faceoffs restore goalkeepers inside the board boundary so they can move and
react normally after every restart.

Build 2 validation: 61,374/61,440 application bytes (66 free), 3,745 static
SRAM bytes, and 211 bytes minimum observed stack margin. All 76 rule and
77 hockey/statistics native scenarios passed, along with 102 UI layouts,
audio/raster/cable checks and four-console normal/dense localhost rematches
at 30.03 FPS with zero missed deadlines or tearing. Real contact assessed the
same minor on all consoles, and its timer froze through shared pause. A clean
parallel asset rebuild reproduced the ROM exactly. Hardware/WAN performance
remains to be tested.
