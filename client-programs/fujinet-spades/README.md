# FujiNet Spades for Uzebox

Four-player partnership Spades to 500, with nil bids, bags, automatic scoring, local practice, hotseat play, bots, direct SNES mouse controls, white blinking card selection and a bordered Back/Quit menu. Uses the existing FujiNet clients' networking, menus, mouse reader and card graphics.

Status: local ROM and shared HTTP service, **not publicly deployed**. No Atari executable, allocated AppKey or public lobby registration is included. A future FujiNet Atari client can join the same authority as Uzebox/UzeNet clients through direct HTTP.

## Rules used here

P1 and P3 are partners; P2 and P4 oppose them. The standard 52-card deck is dealt out, thirteen cards per seat. Aces are high. Bidding begins left of dealer and proceeds clockwise once; everyone bids 0–13. Zero is nil, a personal promise to take no tricks. The first online dealer is chosen randomly; local games begin with P1 dealing. Dealer rotates clockwise after every hand.

The player left of dealer leads. Follow the led suit whenever possible; otherwise discard any card or trump with a spade. Highest spade wins, or highest card in the led suit if no spade was played. Winner leads next. Spades cannot be led until broken by a previous spade play, unless the leader holds only spades. There is no required opening card, and a void player may trump on the first trick.

Contracts combine the partners' non-nil bids. Making the contract scores ten per bid trick plus one per overtrick; being set loses ten per bid trick. A successful nil adds 100, a failed nil loses 100. Failed-nil tricks do not help the partner's contract; they count only as bags, each worth one point. Ten accumulated bags cost 100 and roll over the remainder. Nil and contract scores are independent; nil bags still accumulate if the partner is set.

Score both teams after all thirteen tricks. If either reaches 500, the higher score wins; tied scores require another hand. There is no negative-score cutoff, blind nil, joker, team minimum bid, combined-bid cap, ten-for-200 or special slam bonus. Fixed-width team totals saturate at ±30,000 to prevent overflow in unusually long matches. This is a stated partnership variant: [Bicycle's rules](https://bicyclecards.com/how-to-play/spades/) cover the core deal/play; [Spades.net's rules](https://www.spades.net/how-to-play) describe nil and bag conventions used here.

## Controls and screen

| Action | Controller | Mouse |
|---|---|---|
| Browse cards | Left / right | Move over visible hand |
| Change hand page | L / R shoulder | PREV / NEXT |
| Set bid 0–13 | Up / down | LESS / MORE |
| Pick bid or legal card | A | Click bid button or card |
| Confirm bid / play | Start | Click middle of bottom instruction line |
| Cancel confirmation | B | Right-click |
| Next deal / rematch | A | Click hand summary |
| Back / Quit | Select, then A | MENU, then BACK / QUIT |

The thirteen-card hand uses two pages. Gold borders mark legal cards; the cursor rapidly blinks white. Picking is separate from confirming. Changing a card selection or bid cancels confirmation. You can browse your own hand while others act; a turn change preserves the page if your hand is unchanged. Back preserves a pending bid/card selection. Quit leaves the table after any in-flight request completes.

The top shows partnership scores and bags. Each seat has B (bid), T (tricks taken) and C (cards remaining), with an arrow for the turn. Nil is marked explicitly. Current trick cards occupy fixed seat columns; the previous trick and its winner remain below for reference. SPADES LOCKED/BROKEN explains the lead restriction. Hand summaries show each team's total and change.

Practice defaults to P1 human and three bots. Hotseat defaults to four humans, with a private-hand handoff screen until A. Local bot play pauses in the menu; online games and polling continue. Bot Options changes each local seat, difficulty and pacing. SPEED changes delay rather than strategy.

Bots use only their own hand and public bids, tricks, void information and history. Easy uses basic high-card bidding and first legal card play. Normal estimates high-card/trump strength, supports the partnership contract and tries to avoid nil tricks. Hard adds void-aware bidding and known-void lead avoidance. Nil cover and bag avoidance are heuristics, not deep search or tournament-strength play. Opponent/partner hidden hands and future deck order are not inspected.

## Online play

Eight four-seat tables. Choose ONLINE, table and identity slot, then PLAY/JOIN. Slots are identities, not seats. The host can use Y BOT OPTIONS during WAIT to reserve empty seats and set bots; human seats are locked. START fills remaining seats with bots and deals. A full human table starts automatically. Reserving P2 lets a friend join P3, so you can partner against bots in P2/P4.

Only your own cards are sent. Other hands remain at the authority; public fields contain counts, bids, tricks and played-card history. Online decks use SystemRandom. At hand end, every human acknowledges the next deal; bots need no acknowledgment. The summary says WAITING FOR OTHER PLAYERS once you have voted. A match rematch similarly requires all humans. A human leaving/expiring ends the game; after everyone leaves, the table resets.

Mutations require the current revision and are not automatically resent. Exact retries are cached. After a lost reply, Start refreshes state; the emulator test drops a successful bid reply and verifies no duplicate bid is sent. Refresh and confirm again after stale rejection.

The direct mouse reader follows UzeVBP and does not use kernel mouse handling. Nintendo and Hyperkin-style SNES mice are intended targets; physical Hyperkin testing remains outstanding. Use the device's own sensitivity button. No music or sound effects are included.

## Build and integration

```powershell
python make_graphics.py
./build.ps1 -Python python
python -m unittest discover -s tests -p 'test_*.py' -v
python tests/test_rom.py
python server/spades_service.py --bind 127.0.0.1 --port 8103
```

Generated graphics are checked in; only regeneration requires Pillow. The Windows build uses the existing Atmel AVR toolchain and MSYS make, with configurable Python/UzeboxRoot/UzenetRoot. Tests use `C:/mingw32/bin/gcc.exe` and `C:/cuzebox-dev-green-led/cuzebox-timer1.exe`. ROM `default/FN_SPADE.UZE`, identity `FNSPADE1`, build 1. Final evidence is in `default/validation.json`.

`python server/install_uzenet.py --uzenet-root C:/uzenet-master --browser` prepares a dry-run integration diff. `--apply` installs opt-in `--spades --spades-port 8103`, browser gateway `(19,12)` and ROM classification. It does not restart services, publish a ROM or register a lobby. Public deployment requires its own service/reverse proxy. Direct HTTP needs no AppKey; optional lobby registration needs an allocated key and actual client downloads.

See [PROTOCOL.md](server/PROTOCOL.md) and [ATARI_CLIENT.md](server/ATARI_CLIENT.md). GPLv3 with reused client code. Card and interface graphics are original generated assets, without publisher artwork.
