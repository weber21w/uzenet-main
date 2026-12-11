Backgammon for Uzebox
====================
Original game: Olivier Sangala. Uzebox port: Lee Weber.

Getting started
---------------
Choose Local play. By default you control Blue (the dark checkers), and the computer
controls White (the light checkers). Change either player in Options.
The opening dice are rolled automatically; the higher roller starts.
On later turns, press A or left click to roll.

Follow the numbered message across the center of the board:
1. Select one of your movable checkers (marked * when hints are enabled).
2. Select a legal destination (now marked *). Your selected source is marked +.
Select the same source again, press B, or right click to cancel the selection.
You can also select another movable source without cancelling first.
The selected stack has a yellow outline. Quadrant-end labels and a Point
readout identify positions; the numbered instruction sits between the dice.

Undo and end turn
-----------------
Press Y, click [Y Undo], or choose Undo in the pause menu to reverse your last
move. Up to all four moves of a double can be taken back, including hits and
bearing off. You cannot undo a roll or a move from an already ended turn.
When you have no moves left, press A or click [End turn] to confirm. Until
then, you can still undo, even if your last move would win the game.
Computer players end their turns automatically.

Controls
--------
Gamepad: D-pad moves the cursor; A selects a checker or destination.
L/R chooses the preferred die if both dice could reach the same destination.
Start opens the pause menu. B cancels a selection.
Y undoes the last move of the current turn.
X offers a double before rolling, if you own the cube or it is unclaimed.

SNES mouse: connect to either controller port. The menu footer shows whether
an SNES mouse is detected. Point to a checker and left click, then point to
its destination and left click again. Click a die to choose it. Right click
cancels a selection; without a selection it opens the pause menu.
In an emulator, configure an SNES mouse on an emulated controller port.
The desktop pointer alone does not enable the emulated SNES mouse device.
Controller and mouse packets are polled directly using the approach from
../UzeVBP/UzeVBP.c. Kernel SNES mouse support and VSYNC controller reads are
disabled; the game owns pointer movement and reads both controller ports.

Menus: D-pad up/down and A/Start, or hover and left click a row.
B/right click goes back. Options changes players, move hints, and CPU pace.
Pause offers Resume, New game, Options, How to play, and Quit to title.
Pause also offers Undo last move. Options includes a Sound on/off switch.

Sound and animation
-------------------
Short synthesized effects play for menus, selection, dice, checker moves,
hits, invalid selections, your turn, and victory. There is no background
music. Moves animate briefly; Fast computer pace skips CPU move animations.
Mouse input is still polled directly, following UzeVBP, without kernel mouse
handling. The board uses a 256x224 screen to leave space for labels and undo.

Board and rules
---------------
Blue moves from point 24 toward point 1; White moves in the opposite direction.
BAR checkers must re-enter before other checkers can move. When all your
remaining checkers are home, choose OFF as the destination to bear them off.
First to bear off all fifteen wins. The game enforces maximum dice usage,
the higher-die rule, hits, blocks, and four moves for doubles.
The counts below the dice show how many uses of each die remain.
When no legal move remains, press A or click [End turn] to pass.
C at the bottom right is the doubling cube value; B/W identifies its owner.
Scores accumulate for this session, including gammons and backgammons.

Build and verification
----------------------
From PowerShell: .\build.ps1 -Python <path-to-python.exe>
Requires the Uzebox kernel, AVR GCC, make, and packrom from the surrounding tree.
The playable ROM is default/FNBACKGM.UZE (also copied as Backgammon.uze).

python tools/generate_graphics.py regenerates the flash graphics.
python tests/test_graphics.py checks the board, glyphs, and checker composites.
The host UI harness can be compiled with:
  gcc -std=c99 -O2 -Itests/stub rules.c tests/test_ui.c -o tests/test_ui.exe
Run tests/test_ui.exe from this directory. It clocks simulated serial input on
both ports and checks gamepad/mouse combinations, hot unplug, button edges,
selection feedback and menu bounds, and writes screen previews.
This harness does not verify electrical mouse timing on real Uzebox hardware.
It also verifies sound event/mute wiring, selection outlines, undo restoration
of hits/doubles/winning moves, and explicit turn confirmation. Audible output
and video timing still require an emulator or hardware play test.

Online status
-------------
Choose Online play to use the saved UNTool connection and Room tunnel 8,
following the current Fuji Battleships client. No additional FujiNet hardware
adapter is needed. The existing Room sidecar must have the --backgammon bridge
enabled and the standalone HTTP Backgammon service running; a ROM update alone does not enable a public
service. Installation and protocol details are in server/PROTOCOL.md.

Left/right selects one of sixteen tables. Up/down selects local seat 1-4.
Use distinct local seats when two clients share the same UzeNet identity.
Tables 1-8 are two-human rooms; 9-16 play against a server-side computer.
The first human is Blue; the second is White. A or Connect/Join enters a room.
The server supplies the opening roll, subsequent dice, legal-turn validation,
cube decisions, scores and rematches. Both humans must agree to a rematch.

Play and undo locally, then End turn submits the complete turn atomically.
Background polls do not overwrite that draft. On a network failure, refresh
checks the server state instead of repeating the roll or move. Explicit
refresh abandons an unsubmitted draft. Online pause offers Resume, Undo,
Refresh server state, How to play, and Leave table.

Leaving a live game forfeits at the current cube value. Inactive seats expire
after 120 seconds. Tables and scores are held in server memory and do not
survive a game service restart. A bridge restart loses its seat/session mapping.
Local play remains available without networking.

Additional tests: tests/test_online_server.py, tests/test_net.c, and the
headless ROM/Room bridge test tests/test_online_rom.py. Its loopback bridge
substitutes authentication; live certificate login and physical hardware are
separate release checks. The protocol is Backgammon-specific and does not
claim interoperability with an unrelated existing FujiNet Backgammon client.

A new Atari/FujiNet client can join the same tables directly over HTTP.
See server/ATARI_CLIENT.md for the exact protocol and server/DEPLOYMENT.md for
the standalone service and optional FujiNet lobby registration. No Atari ROM
or public lobby listing has been published by this project yet.
