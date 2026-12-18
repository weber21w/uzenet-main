# FujiNet Stratego-style strategy for Uzebox

Full 10×10 board, two 40-piece armies, private setup, hidden enemy ranks, lakes, long-range Scouts, combat reveals, bots, direct SNES mouse controls, a flashing white cursor, legal-target hints, and a bordered Back/Quit menu. Original graphics and rule code reuse the existing FujiNet clients' transport, input and menu structure.

Status: local project and shared HTTP service, **not publicly deployed**. No Atari executable, allocated AppKey or public lobby listing is included. A future FujiNet Atari client can join the same service as UzeNet clients using the documented HTTP protocol.

## Army and objective

Red P1 starts on the bottom four rows and moves first. Blue P2 starts on the top four rows. Each army has:

| Rank | Piece | Count |
|---|---|---:|
| 10 / M | Marshal | 1 |
| 9 | General | 1 |
| 8 | Colonel | 2 |
| 7 | Major | 3 |
| 6 | Captain | 4 |
| 5 | Lieutenant | 4 |
| 4 | Sergeant | 4 |
| 3 | Miner | 5 |
| 2 | Scout | 8 |
| 1 | Spy | 1 |
| B | Bomb | 6 |
| F | Flag | 1 |

Capture the enemy flag, or leave the enemy with no legal move. Higher numbers win combat. Equal ranks remove both pieces. Only a Miner survives attacking a Bomb. A Spy defeats a Marshal only when the Spy attacks; a defending Spy loses to a Marshal. Bombs and flags do not move. Scouts move and attack any unobstructed distance along a row or column; all other movable pieces move one square orthogonally. Pieces cannot jump, enter the eight lake squares or move diagonally.

## Setup and controls

Random armies start with flags on their back row. You may swap any two own starting squares, including flags and bombs, before locking your army. X shuffles your army again. Ready locks only your setup; battle starts once both players are ready. Bots are ready automatically. A full human table starts setup automatically; the host can fill an empty opponent seat with a bot.

| Action | Controller | Mouse |
|---|---|---|
| Move cursor | D-pad | Move over board |
| Pick a piece | A | Click own piece |
| Pick swap destination / movement target | A again | Click destination |
| Execute picked swap / move | Start | Click SWAP / PLAY |
| Cancel selection | B | Right-click |
| Shuffle own unlocked army | X | X MIX |
| Lock setup | Start with no piece selected | READY |
| Back / Quit | Select, then A | MENU, then BACK / QUIT |

White blinking marks the cursor, gold borders show legal destinations, and cyan marks the selected source. Picking a target does not execute it until Start / PLAY. Changing the target cancels its confirmation. During battle, clicking another own movable piece reselects the source. During setup, the second click selects the swap destination. If a source is picked but no target is confirmed, Start asks you to select a target or cancel rather than silently locking setup. The sidebar names the visible rank under the cursor and shows the last combat's ranks and outcome.

Practice defaults to human Red against a Blue bot. Hotseat defaults to two humans and hides ranks at setup and turn handoffs until A reveals the next army. Local bot play pauses in the menu. Online games and opponent actions continue while menus are open. Bot Options supports human/bot seats and Easy, Normal or Hard heuristics; SPEED is only the pacing delay. Bots score moves using their own army, public movement and revealed ranks. They do not consult hidden enemy ranks.

## Explicit rule choices

This is an independent Stratego-style implementation, with these documented choices beyond the core [publisher rules](https://www.playmonster.com/wp-content/uploads/2018/06/7471_Classic_English_Rules.pdf):

- Modern ascending ranks: Spy 1, Scout 2, Marshal 10, displayed as M.
- A Scout may move and attack in one turn; moving farther than one square reveals it.
- Combat reveals both participating ranks. Surviving revealed ranks remain visible as a memory aid; an ordinary one-step move reveals only that a piece has moved.
- The same piece may traverse the same pair of squares on three consecutive own turns; the fourth reversal is rejected. Moving a different piece or choosing a different destination resets that player's sequence.
- After 200 consecutive moves without combat the game draws. Combat resets that counter. General pursuit/tournament chasing restrictions are not implemented.
- Both armies are revealed at game end. There are no takebacks, clocks, save/resume, ranked matchmaking, or alternate small-army editions.

## Shared FujiNet service

Eight two-player tables. Join ONLINE, select a table and identity slot, then PLAY/JOIN. The slot is an identity, not an army. During WAIT the host can use Y BOT OPTIONS, then START to fill the opponent seat with a bot and begin setup. Online armies use SystemRandom shuffling; only your own setup is sent to you. Enemy setup is replaced by anonymous pieces. Opponent swaps and shuffles do not expose their ranks.

Each new mutation requires the latest revision. Exact retries are cached, and mutations are never automatically resent. After a network error, Start refreshes the state; the recovery test drops a successful move reply and checks that no duplicate move is sent. A human leaving or expiring ends the current game; after everyone leaves the table resets. Rematches require all humans ready and begin with fresh private setups.

The mouse reader polls SNES ports directly, following UzeVBP, with kernel mouse handling disabled. Nintendo and Hyperkin-style SNES mice are intended targets, but physical Hyperkin testing is outstanding. Use the mouse's own sensitivity button. There is no music or sound effect playback.

## Build and integration

```powershell
python make_graphics.py
./build.ps1 -Python python
python -m unittest discover -s tests -p 'test_*.py' -v
python tests/test_rom.py
python server/stratego_service.py --bind 127.0.0.1 --port 8101
```

Generated graphics are checked in; regenerating them requires Pillow. The Windows build uses the existing Atmel AVR toolchain and MSYS make, with configurable Python, UzeboxRoot and UzenetRoot. Native tests use `C:/mingw32/bin/gcc.exe`; emulator tests use `C:/cuzebox-dev-green-led/cuzebox-timer1.exe`. ROM: `default/FN_STRAT.UZE`, identity `FNSTRAT1`, build 1. Final evidence is in `default/validation.json`.

`python server/install_uzenet.py --uzenet-root C:/uzenet-master --browser` prepares a dry-run integration patch. `--apply` installs opt-in `--stratego --stratego-port 8101` dispatch, browser gateway `(17,12)` and ROM classification. It does not restart, publish or register anything. A public service requires its own service unit/reverse proxy and downloadable ROM. Direct HTTP needs no AppKey; optional lobby publishing needs an allocated key and real client downloads.

See [PROTOCOL.md](server/PROTOCOL.md) and [ATARI_CLIENT.md](server/ATARI_CLIENT.md). GPLv3 with the reused client code. Stratego is a Jumbo trademark; this hobby implementation is not an official Jumbo product.
