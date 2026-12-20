# FujiNet Quoridor for Uzebox

Two- and four-player pawn racing and fence placement on a full 9×9 board.
The Uzebox client supports gamepads, direct SNES mouse polling, mixed local
human/bot seats, and shared online tables. The companion HTTP authority lets a
future Atari/FujiNet client join the same game as an UzeNet client.

Quoridor is by Mirko Marchesi / Gigamic. The implementation follows the
[publisher's rules](https://export.gigamic.com/wp-content/uploads/2021/01/INS-RULES-QUORIDOR_10-2016.pdf),
including single-pawn jumps, side jumps when the landing behind that pawn is
blocked, and route checks for **every** player before accepting a fence.
Artwork is original; no publisher graphics are included. Code is GPL-3.0-or-later.

## Play

Choose Practice, Hotseat, or Online. Local games support two or four colors;
two-player games use opposite colors P1 (blue) and P3 (red). Four-player games
also use P2 (green, west) and P4 (yellow, east). Colored board edges and the
sidebar's TO N/E/S/W indicate goal directions. Each pawn races to its opposite
edge. Every turn is a pawn move or one fence; fences cannot cross, overlap, or
remove any player's route to a goal. Players start with ten fences each in a
two-player game and five each in a four-player game. The starting player is
chosen by the server RNG / local PRNG, and play proceeds clockwise.

- D-pad moves the cell or fence-anchor cursor.
- **X** cycles MOVE / horizontal fence / vertical fence. **Y** changes fence
  orientation, or enters fence mode from pawn mode.
- **A** selects the current legal action as a preview. **Start** commits it.
  **B** cancels the preview. Nothing is sent merely by hovering or selecting.
- The cursor flashes white; legal pawn destinations are gold. A fence preview
  flashes white and gold when allowed, or white and red when invalid. OK / NO
  in the sidebar reports validity. Moving the cursor cancels its selection.
- The sidebar shows W followed by fences remaining, then H (human) or B (bot).
- **Select** opens the bordered BACK / QUIT menu. Back preserves the preview;
  Quit returns to the title and leaves the online table. Local play pauses,
  including bot delays. Online polling, other humans and server bots continue.
- On a network error, **Start** polls to learn the current position; uncertain
  turns are never blindly replayed. Select / Quit is also available after errors.
- After a win, **A** readies for a rematch. Only online humans need to ready.

Mouse in either SNES port: point at a square or fence anchor and left-click to
select it. Click PLAY to commit, MODE to cycle tools, ROT to rotate, or MENU to
open Back/Quit. Right-click cancels a preview, or backs out of a menu. Bot/menu
rows accept hover and click. The direct reader reuses the Chinese checkers /
UzeVBP approach with conservative timing targeting Nintendo and Hyperkin
SNES-port mice. Kernel mouse code is disabled; there are no sensitivity-cycle
commands. Physical mouse hardware still needs testing. The Radio mixer is silent.

The official rules do not specify a temporarily immobile-turn procedure. This
client allows **Start with no preview** to pass only if neither a pawn move nor
any legal fence placement exists. Server bots use the same forced-pass convention.
There is no voluntary pass, tournament clock, repetition draw or adjudication.

## Bots and friends

BOT OPTIONS before a local game lets each active color be Human or Bot, including
P1. Practice presets P1 human and the other colors bots; Hotseat presets all
humans. Changing mode/player count reapplies the preset. All-bot local games
are possible. Bot difficulty and speed are shared settings:

- Easy makes varied legal moves, occasionally placing a fence; it takes an
  immediate win.
- Normal balances shortest-route progress and fences that delay an opponent.
- Hard also weights nearby threats, all opponents' delays and fence scarcity,
  and penalizes immediate reversals more strongly. It is a bounded heuristic,
  not a deep search. All levels obey the same full legality checks.
- Fast / Normal / Slow wait about 0.2 / 0.75 / 2 seconds, plus computation time.

Online tables 1–4 have two seats, and 5–8 have four. Join first; the host (lowest
occupied human chair) presses Y or clicks BOTS while waiting. Existing human
seats are locked. Reserve empty colors as Bot and save with B. Friends join
unreserved seats. Start / FILL turns all remaining empty seats into bots and
starts the game. A full table of humans starts automatically. Bots execute on
the shared service, so all platforms observe the same actions. Quitting or
expiring during play ends that table; disconnected humans are not replaced.

## Build and test

Run `./build.ps1 -Python <python-executable>` from this folder. The script expects
the AVR toolchain, MSYS make, Uzebox kernel and adjacent UzenetRadio sources;
root overrides are supported. Graphics headers are checked in. Regenerate with
`python make_graphics.py` using Pillow; set UZEBOX_ROOT if needed. Mode 3 renders
256×224 with 199 flash tiles, all pawn/goal/cursor composites included.

ROM: `default/FN_QUORI.UZE`, identity `FNQUORI1`, build 1.
Host checks require:

```
gcc -O2 tests/rules_check.c -o default/rules-check.exe
gcc -O2 tests/bots_check.c -o default/bots-check.exe
gcc -O2 tests/mouse_check.c -o default/mouse-check.exe
python -m unittest discover -s tests -p "test_*.py" -v
python tests/test_rom.py
```

The ROM test uses the installed headless emulator, real HTTP service, a scripted
Room login bridge and a direct HTTP peer. It verifies previews, cancellation,
fence crossing rejection, local bots, four-player play, dropped replies,
Back/Quit, mixed human/bot online play and polling through the popup. Emulator
path is set inside that script. Screenshots and request receipts are saved in
`default/rom-test/`.

## FujiNet service

Run `python server/quoridor_service.py --bind 127.0.0.1 --port 8098`.
For a public deployment, expose that service behind an HTTPS reverse proxy and
redact query strings from logs. The UzeNet bridge calls loopback HTTP; there is
no new hardware adapter. See [PROTOCOL.md](server/PROTOCOL.md) and the
[Atari client guide](server/ATARI_CLIENT.md).

`python server/install_uzenet.py --uzenet-root <checkout> --browser` prepares a
reviewable integration patch; `--apply` installs opt-in dispatch/allowlists.
Enable `--quoridor --quoridor-port 8098` on the existing Room sidecar after
starting the service. The installer never restarts or publishes anything.

This project is not deployed to uzenet.us yet. No Quoridor AppKey has been
allocated and no Atari executable is included. Direct HTTP play needs no AppKey.
`server/lobby.example.json` intentionally has no key or client downloads; lobby
registration is opt-in after allocation and publication of real clients.
