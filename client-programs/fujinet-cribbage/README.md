# FujiNet Cribbage for Uzebox

Two-player cribbage to 121, with automatic scoring, two-peg score tracks, private hands and crib, local practice, hotseat play, bots, direct SNES mouse controls, white blinking selection and a bordered Back/Quit menu. Code and networking reuse the existing FujiNet clients; card/peg art and cribbage rules are included here.

Status: local ROM and shared HTTP service, **not publicly deployed**. No Atari executable, allocated AppKey or public lobby registration is included. A future FujiNet Atari client can join the same service as Uzebox/UzeNet clients through the documented direct HTTP protocol.

## Playing

Each player receives six cards and discards two to the dealer's crib. After both discard, an automatic cut reveals the starter; a Jack awards the dealer two for heels. Non-dealer leads pegging. Play alternates while the cumulative count stays at or below 31. If unable to play, call Go; the other player may continue until the sequence ends. The last player earns one, or two for exactly 31, without an extra last-card point. The other player leads the next sequence, skipping an empty hand.

Pegging scores fifteens, pairs/triples/quads and consecutive-rank runs in any order. Suits do not score during pegging. After all eight cards are played, count non-dealer's hand, dealer's hand, then crib. The show screen gives separate fifteen, pair, run, flush and nobs totals. Each highlighted count is awarded only after NEXT. After the crib, NEXT DEAL alternates the dealer and deals again. First to reach 121 wins immediately, including from heels, go, pegging or the first hand counted.

The four kept cards plus starter score the hand. A four-card hand flush counts four, or five with a matching starter; a crib flush needs all five. A kept Jack matching the starter's suit scores one for nobs. Scoring follows the core [American Cribbage Congress rules](https://www.cribbage.org/NewSite/rules/rulebook_2025.pdf), with automatic counting and no muggins, manual claims, penalties, betting or skunk match-point statistics. The first online dealer is chosen randomly; local matches begin with P1 as dealer. Cutting and dealing are automatic rather than physical cut/deal procedures. Only two-player six-card, 121-point play is implemented.

## Controls

| Action | Controller | Mouse |
|---|---|---|
| Choose card | Left / right | Move over your hand |
| Mark/unmark crib discard | A | Click card |
| Confirm two discards | Start | Click instruction line above hand |
| Pick pegging card | A | Click legal card |
| Play picked card | Start | Click instruction line above hand |
| Go, only when unable to play | X | X GO |
| Clear selection | B | Right-click |
| Count / next deal / rematch | A | Click show screen |
| Back / Quit | Select, then A | MENU, then BACK / QUIT |

Two discard choices are cyan. The current card flashes white, and legal pegging cards have gold borders. Played cards show dashes. Discard choices survive the other player's discard and the Back menu. Moving to another pegging card cancels its confirmation. Input stays responsive while local bots calculate discard expectations in small steps across frames.

The top board has four streets of thirty holes per player, alternating direction. Filled colored pegs show the current score and outlined pegs the previous score. The start hole sits next to the labels and the finish hole represents 121. Numeric scores remain visible. The cut card and public pegging history occupy the middle; your hand is below. During the show, the layout changes to display both kept hands, crib and scoring breakdown.

Practice defaults to P1 human and P2 bot. Hotseat hides hands at discard and pegging handoffs until A reveals the next player's hand. All hands/crib become public at the show or game end. Local bots pause in the menu; online play and polling continue. Bot Options sets human/bot seats, Easy/Normal/Hard and pacing. SPEED changes delay, not difficulty.

Easy uses simple first choices. Normal estimates kept-hand value using sampled starters and a crib heuristic, then favors immediate pegging points. Hard evaluates all possible starters outside its six own cards and uses additional pegging heuristics. Neither level reads opponent hands, hidden crib cards or the actual future starter. These are heuristic bots, not deep search or tournament-strength AI.

## Online play

Eight two-player tables. Choose ONLINE, table and identity slot, then PLAY/JOIN. Slots identify clients, not seats. While waiting, the host can use Y BOT OPTIONS, then START to fill the other seat with a bot and deal. Two humans start automatically. During counting, both humans acknowledge each stage; bots need no acknowledgment. If you have acknowledged, the screen says WAITING FOR OTHER PLAYER. Hotseat uses one shared acknowledgment per stage.

Only your six original cards and own kept hand are sent privately. Opponent kept cards and crib are withheld until the show or game end. Before that, the opponent's used-card field exposes only a count, not sorted hand indices. Online decks use SystemRandom shuffling. The public record contains only played cards, their owners, the current segment and awarded scores. A departing or expired human ends the game; once all humans leave, the table resets. A rematch needs all humans ready and starts fresh at 0–0.

After an uncertain network reply, Start refreshes the table. Mutations are not automatically resent. The server caches exact retries and requires current revisions for new mutations. The emulator test drops a successful discard reply and checks that it is recovered without discarding twice.

The mouse is polled directly in the UzeVBP style, with kernel mouse handling disabled. Nintendo and Hyperkin-style SNES mice are intended targets; physical Hyperkin testing remains outstanding. Use the device's hardware sensitivity button. No music or sound effect playback is included.

## Build and integration

```powershell
python make_graphics.py
./build.ps1 -Python python
python -m unittest discover -s tests -p 'test_*.py' -v
python tests/test_rom.py
python server/cribbage_service.py --bind 127.0.0.1 --port 8102
```

Generated graphics are checked in; regeneration requires Pillow. The Windows build uses the existing Atmel AVR toolchain and MSYS make with configurable Python/UzeboxRoot/UzenetRoot. Native tests use `C:/mingw32/bin/gcc.exe`; emulator tests use `C:/cuzebox-dev-green-led/cuzebox-timer1.exe`. ROM `default/FN_CRIBB.UZE`, identity `FNCRIBB1`, build 1. Final hashes and test results are recorded in `default/validation.json`.

`python server/install_uzenet.py --uzenet-root C:/uzenet-master --browser` prepares a dry-run diff. `--apply` installs opt-in `--cribbage --cribbage-port 8102`, gateway mapping `(18,12)` and browser ROM classification. It does not restart services, publish ROMs or register a lobby. Public installation needs its own service/reverse proxy. Direct HTTP needs no AppKey; optional lobby publishing requires an allocated key and real client downloads.

See [PROTOCOL.md](server/PROTOCOL.md) and [ATARI_CLIENT.md](server/ATARI_CLIENT.md). GPLv3 with reused client code. No external image assets or publisher artwork are used.
