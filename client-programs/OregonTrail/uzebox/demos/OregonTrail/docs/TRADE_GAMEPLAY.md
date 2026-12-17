# Trade gameplay and Fort Kearney (Pass 63)

The live Uzebox comparison now continues the same party from the original
departure through three travel legs, both early river crossings, Mary's typhoid,
a trade attempt and its rest day. Fort Kearney matches **April 19, 1848 / 1,719
food / 304 miles / RNG 801e9b93ad**. Inventory and all condition/duration fields
match, including Mary's typhoid with five days remaining. Health is 48.0078125
versus 48.0043329746, a Q8 difference of 0.0034795.

There is no intervening state/RNG replacement after departure. This is semantic
checkpoint comparison, not frame-synchronous Apple-II input playback.

## Original trade behavior

`trade_game.c` ports TRADE.LIB 50010–50040 into a shared native/AVR core. Source
listings and hashes are generated under `data/generated/daily/`.

The original chooses the requested and offered item with two seven-item range
draws, adjusting equal item indices. Its third draw sets the emigrant's price
premium, `1 + 1.2*RND`. Source S$ prices include ammunition boxes divided into
twenty bullets. The quantities truncate the price ratio or its reciprocal;
food/ammunition exchanges then scale both quantities by fifty.

The fourth draw checks availability even if capacity already rules out the
offer. Spare parts are capped at three of each, food at 2,000, and oxen at
20. Insufficient requested stock stops before the pronoun draw. Only a viable
offer consumes the fifth draw selecting He/She. Preparing changes RNG alone;
accepting applies the item exchange, and declining preserves inventory.

**Every completed attempt consumes one rest day**, including no offer,
insufficient inventory and declined offers. That day advances weather, food,
health and condition duration without moving the wagon. The old port omitted
this day and used byte/modulo draws and a Q8 price premium.

The TAS's attempt requests 205 bullets for one wheel, but the party already has
three wheels, so no offer is available. The observed four original RNG draws
end at `7f051cff3f`. After acknowledgment, the rest day reaches April 16 with
1,764 food, remaining distance 83 miles, Mary's duration eight and RNG
`80228237bd`. Continuing reaches Fort Kearney on April 19.

## Checks

```sh
python3 tools/build_trade_vectors.py  # existing, hash-verified original captures
python3 tools/verify_trade_game.py    # normal preflight; no emulator/firmware needed
python3 tools/compare_tas_gameplay.py --emulator /path/to/cuzebox
```

`tests/fixtures/trade_original.json` retains the original offer fields, four RNG
calls and before/after/arrival snapshots. The native check verifies that original
trade and its day, plus one continuous party from Independence to Fort Kearney.
Separate source boundary checks cover insufficient bullets, declining a viable
offer, accepting its item exchange, and rejecting an unavailable offer. Those
boundary cases are not additional original TAS executions.

The actual AVR check acknowledges the typhoid notice, interrupts travel after
April 15's daily update, chooses trade, checks the no-offer fields and RNG,
acknowledges it, checks the rest day and continues to Fort Kearney. Records are
in `tests/results/trade_game_native.json` and
`tests/results/tas_accuracy/port_comparison.json`. Screenshots include
`port_mary_typhoid.png`, `port_trade_unavailable.png` and
`port_fort_kearney.png`.

Deploy only `default/OREGON85.UZE`. Assets, the menu, journey/hunting and endgame
programs all remain in the padded packrom `dependency=` payload. The party
wire ABI is version 4 / 123 bytes; no loose runtime files are needed.

## Remaining differences

The rational price calculation retains the full projected RNG fraction, but
does not emulate every Applesoft floating-point multiply/divide rounding edge.
Fractional oxen and original cached-factor timing remain incomplete. The current
wire bounds clothing/ammunition counts to 65,535. Unobserved guide/ferry/loss cases,
other event branches, death/graves/compaction, forced spare/zero-ox trading,
event Return-to-command behavior and persistent hazards retain their existing
exceptions. Pass 66 corrects seasonal fruit probability freezing. Pass 67 now
checks the observed route continuously through Oregon, including the guide
offer/payment, Barlow and live-party scoring; see `TAS_CONTINUOUS_ROUTE.md`.

Pass 64 extends continuous verification through Chimney Rock and Fort Laramie,
including pictures/music and mixed controls; see `LANDMARK_SCENES.md`. The
route beyond Fort Laramie is not yet certified continuously. Rendering, controls, Top Ten,
minigame RNG, cadence and physical hardware also retain their open exceptions.
The 1,798-point score comparison still uses the original arrival state.
