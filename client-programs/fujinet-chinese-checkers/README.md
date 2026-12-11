# FujiNet Chinese Checkers

Full 121-hole board at 256Ã—224 on Uzebox, with all six marble colors, patterned
marbles, destination highlights, jump drafts and undo. Mode 3 uses 162 flash tiles,
including every possible color and selection overlay on every socket.

Choose Practice (P1 versus computer opponents by default), Hotseat, or Online. Local games
support 2, 3, 4 or 6 colors. Online tables 1â€“2 have two players, 3â€“4 three,
5â€“6 four, and 7â€“8 six. Online humans take the first unreserved seat in join order. The host can reserve
bot seats and fill the remaining empty seats with server-controlled bots.

## Playing

- Menu: Up/Down selects a row, Left/Right changes it; A changes/selects a row,
  Start starts. A on PLAY / JOIN starts too.
- Board: Left/Right, Up/Down move the cursor along four grid directions;
  L/R shoulders give the other two diagonals. Holding a direction repeats.
- A selects your marble, then selects each landing square. Gold empty sockets
  show legal next landings. The cursor flashes white about five times per second; gold marks the
  draft and legal landings. The moving marble is drawn at its draft landing.
- B undoes one landing, or cancels the selection. Start commits the complete
  turn. A single step also needs Start, so an accidental selection is reversible.
- Select opens a bordered **GAME MENU**. **BACK** resumes with the draft intact;
  **QUIT** returns to the title menu and leaves an online table. B or Select
  closes the popup. Online Start refreshes after a network error.
  X passes online only if no legal move exists; the server checks this.
- SNES mouse in either controller port: move to a hole and left-click to
  select/land; right-click undoes. Click END or UNDO in the right panel.
  Click MENU at the bottom of the right panel for BACK / QUIT.
  Menu row clicks change that row, and PLAY / JOIN starts.

Mouse input follows `UzeVBP` direct controller polling. Kernel mouse support is
disabled. Build 3 uses conservative clone timing: 12 µs latch, 16 µs latch-to-clock,
6 µs clock-low before sampling, 16 µs clock-high, and an additional 16 µs between
bytes. This targets Nintendo and Hyperkin **SNES-port** mice; it sends no software
sensitivity commands. Hyperkin uses its physical sensitivity button. Headers,
buttons and signed-magnitude motion decoding are tested, but physical mouse
hardware still needs verification. Timing rationale: [Uzebox hardware testing](https://uzebox.org/forums/viewtopic.php?start=60&t=11101).
A mouse cursor snaps to the nearest hole within the board. The build
currently uses Radio's silent mixer, so this version has no music or sound effects.

Local play pauses while the game menu is open, including bot delays. Online
polling continues to keep the seat alive; other players and server bots keep
playing, as the popup indicates. Quit waits for an in-flight request to finish
before sending LEAVE. A network failure is shown so quitting can be retried.

## Bot options

Before a local game, select **BOT OPTIONS** and press A. Each active color can be
Human or Bot, including P1; inactive colors show OFF. Practice and Hotseat are
presets, and these seat choices let you mix multiple local humans with bots or
watch an all-bot game. Changing the mode or player count reapplies that preset.

Choose a shared difficulty and speed for the bots:

| Setting | Behavior |
|---|---|
| Easy | Random legal steps/jump endpoints; takes an immediate win |
| Normal | Favors progress toward the opposite tip and avoids immediate reversals |
| Hard | Also considers empty goal holes, lagging marbles, leaving home and jump chains; penalizes reversals more strongly |
| Fast / Normal / Slow | About 0.2 / 0.75 / 2 seconds between bot turns, plus local computation time |

Difficulty changes the move search scoring. Hard is a stronger positional
heuristic, not a deep game-tree search. All levels use the same legal jump rules.
Use Up/Down to select an option, Left/Right or A to change it, and B or Start to
return. Mouse row clicks work too. The sidebar marks human colors H and bots B.

Online, join a table first. While it is waiting, the host (lowest occupied human
chair) presses **Y** or clicks **BOTS** to open setup. Existing human seats are
locked. Mark empty colors Bot to reserve them, choose level/speed, then B saves.
Friends join the other seats. **Start**, or clicking **FILL**, fills every remaining
empty seat with a bot and starts. A full table of humans starts automatically.
Only the host can change setup or start early. Setup closes if the game starts
while you are editing. Settings are fixed during play and retained for rematches;
only humans need to ready. Bots run on the shared service, so Uzebox and future
HTTP clients see the same moves. Human departure still ends the current table;
bots do not automatically replace disconnected humans.

## Rules used here

Ten marbles per active color. Two players use opposite camps, three use alternating
camps, four use two opposing pairs, and six use all camps. Race all ten marbles to
the opposite camp. A turn is one adjacent step or any chain of adjacent jumps
over occupied holes into empty holes. Jumped marbles remain. No mixed step/jump
turns, repeated landings, captures or long-distance jumps. A marble that lands in
its goal camp must stay there on subsequent landings and turns. Other camps may
be entered. The first completed goal wins; all online humans ready for a rematch.
There is no special anti-blocking victory rule, turn timer, or draw adjudication.
Bots can chain jumps; none of the heuristic levels guarantees a solution against
deliberate blocking.

## Build and validation

From this directory, run `./build.ps1 -Python <python-with-Pillow>` on Windows.
Graphics headers are checked in. To regenerate them, run `python make_graphics.py`;
set `UZEBOX_ROOT` if your Uzebox checkout is elsewhere. AVR toolchain and adjacent
UzenetRadio sources are required. ROM: `default/FN_CHNCK.UZE`; identity `FNCHNCK1`.

Compile the host parity runner with
`gcc -O2 tests/rules_check.c -o default/rules-check.exe` and
`gcc -O2 tests/bots_check.c -o default/bots-check.exe` and
`gcc -O2 tests/mouse_check.c -o default/mouse-check.exe`, then run
`python -m unittest discover -s tests -p "test_*.py" -v`.
`python tests/test_rom.py` tests the real AVR ROM through the local emulator and
HTTP service, including bot configuration, a mixed human/bot table, a scripted direct-HTTP
peer and a dropped move response.
The emulator path is configured near the start of that script. Screenshots and
request receipts are under `default/rom-test/`.

## Shared service and future Atari client

Run `python server/checkers_service.py --bind 127.0.0.1 --port 8097`.
An Atari/FujiNet client can use this same HTTP game authority directly; Uzebox
uses the existing UzeNet Room bridge. See [the protocol](server/PROTOCOL.md) and
[Atari notes](server/ATARI_CLIENT.md). No new hardware adapter is needed.

`python server/install_uzenet.py --uzenet-root <checkout> --browser` prepares a
reviewable integration patch. `--apply` installs the opt-in dispatch and allowlist;
enable `--chinese-checkers --chinese-checkers-port 8097` on the Room sidecar.
Nothing is restarted or publicly published by this script. Bind a public reverse
proxy to the standalone service if exposing it outside the machine.

Published on **uzenet.us**, catalog ID **35**, build **3**.
[Play in the browser](https://uzenet.us/try/) (choose Chinese Checkers) or
[download the ROM](https://uzenet.us/api/roms/35/download). The direct HTTP base is
`https://uzenet.us/chinese-checkers/`. See [publication details](server/PUBLISHED.md)
and [deployment notes](server/DEPLOYMENT.md). No FujiNet AppKey is allocated
and no Atari executable is included. `lobby.example.json` deliberately leaves the
AppKey and client downloads empty; registration is opt-in after those exist.

Networking/bootstrap and build scaffolding reuse the adjacent FujiNet Bridge /
Stud projects and UzenetRadio. Board artwork and Chinese checkers rules are new.
GPL-3.0-or-later; see LICENSE.txt.
