# FujiNet Blokus for Uzebox

Classic four-color Blokus on a complete 20×20 board, with all 21 free polyominoes per color, practice bots, hotseat play, direct SNES mouse polling, a flashing white cursor/shape preview, and a bordered Back/Quit menu. Original graphics and rules code; transport and menu structure reuse FujiNet Quoridor, Chinese Checkers and UzenetRadio.

Project status: local ROM and shared HTTP service; **not publicly deployed**. No Atari executable, allocated AppKey, or public lobby registration is included. The HTTP protocol allows a future FujiNet Atari client to join the same tables as the Uzebox client through the UzeNet bridge.

## Playing

Practice defaults to P1 human and P2–P4 bots. Hotseat defaults to four humans. Bot Options lets you change each local color between human/bot, choose Easy/Normal/Hard, and set Fast/Normal/Slow pacing. SPEED changes the delay between turns, not the rules or difficulty. Four-color play is implemented; the official two-player, two-colors-each team variant and shared-color three-player variant are not implemented.

Blue P1 starts at the upper-left, yellow P2 upper-right, red P3 lower-right, green P4 lower-left. Play proceeds in that order. Your first piece must cover your corner. Later pieces must touch your color at a corner and cannot share an edge with your color. Pieces may touch opponents along either edges or corners. Rotate and reflect freely before placement. Placed pieces stay fixed.

Controls:

| Action | Controller | Mouse |
|---|---|---|
| Move piece anchor | D-pad | Move over board |
| Select an unused piece | L / R shoulder buttons | Click a numbered rack entry |
| Rotate / reflect | X / Y | Click X ROTATE / Y FLIP |
| Confirm preview | A | Left-click board |
| Place confirmed preview | Start | Click START GO |
| Cancel preview | B | Right-click |
| Pass if no piece fits | Start without a confirmed preview | Click PASS |
| Back / Quit | Select, then A | Click SEL MENU, then Back / Quit |

The cursor is the top-left of the normalized shape, including any empty cells inside its bounding box. White flashes identify the preview; gold means legal, red means illegal. The separate shape display shows orientation. Numbers 01–21 correspond to the stable piece IDs in the protocol; used pieces show `--`. A preview never sends a move until you choose START GO. Changing its position, shape, rotation, or reflection cancels confirmation. An invalid pass is rejected; it does not forfeit your turn.

A color with no legal move passes permanently. When all four colors are out, each unplayed square scores −1. Playing all pieces scores +15, or +20 if the one-square piece was last. Highest score wins; ties are shown together. Rules follow [Mattel's official instructions](https://service.mattel.com/instruction_sheets/R1983%20-%20Blokus.pdf).

The mouse uses the direct UzeVBP-style SNES port reader with conservative timing, strict signatures and signed motion, with kernel mouse handling disabled. Nintendo and Hyperkin-style SNES mice are the intended targets; physical Hyperkin hardware has not been tested. Mouse sensitivity changes use the device's button. No music or sound effects are included.

## Online play

Choose ONLINE, table 1–8 and an identity slot, then PLAY/JOIN. Every table has four colors. The host is the lowest occupied human color. During WAIT, the host can use Y BOTS to reserve empty seats, set difficulty/pacing, and save. Human seats are locked. FILL reserves all remaining seats for bots and starts; four humans start automatically. Reserved bots cannot be joined as humans. Only human players ready for a rematch. A human leaving ends that game; after everyone leaves the table resets.

Online play continues while the Back/Quit popup is open; local bot play pauses. Network failures require Start to refresh. Mutations are never automatically resent. The service returns cached replies to exact retries and requires the current revision for new mutations. A refresh resolves an uncertain placement without duplicating it.

## Build and run

From this folder on Windows:

```powershell
python make_pieces.py
python make_graphics.py
./build.ps1 -Python python
python -m unittest discover -s tests -p 'test_*.py' -v
python tests/test_rom.py
python server/blokus_service.py --bind 127.0.0.1 --port 8099
```

The build script uses the existing Atmel AVR and MSYS make installation. Override Python, UzeboxRoot and UzenetRoot as needed. The native tests currently use `C:/mingw32/bin/gcc.exe`; the emulator test uses `C:/cuzebox-dev-green-led/cuzebox-timer1.exe`. Generated assets are checked in, so rebuilding the ROM does not require Pillow unless changing graphics.

ROM: `default/FN_BLOKU.UZE`, identity `FNBLOKU1`, build 1. See `default/validation.json` for the final build and test record.

`server/install_uzenet.py --uzenet-root C:/uzenet-master --browser` prepares an integration diff without changing the shared checkout. `--apply` installs the opt-in `--blokus --blokus-port 8099` bridge, browser gateway mapping `(15,12)`, and ROM classification. It does not start or restart anything, publish a ROM, open a port, or register with a lobby. Run the standalone service separately. A public installation needs its own service/reverse proxy and downloadable ROM.

See [PROTOCOL.md](server/PROTOCOL.md) and [ATARI_CLIENT.md](server/ATARI_CLIENT.md). Bot search is bounded, nonrecursive and deterministic in C/Python: Easy takes a first legal large piece; Normal favors large pieces and center expansion; Hard also values corner access and blocking. These are heuristic levels, not deep strategic search. Generated orientations and packed state keep the AVR implementation small.

GPLv3, following the reused client code. Blokus is a Mattel trademark; this is an independent hobby implementation, not an official Mattel product.
