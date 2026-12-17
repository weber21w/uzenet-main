# Applesoft random generator (Pass 60)

The primary journey now uses the original five-byte Applesoft RNG state.
`oregon_random.c` reproduces ROM `$EFAE` and its constants at `$EFA6/$EFAA` with
byte arithmetic: multiply, add, mantissa-byte exchange, normalization and rounding.
The 40-bit intermediate must be truncated **before** normalization, as the ROM
does. A regression seed (`761f5ffba5`) distinguishes that from a mathematically
more precise product, which gives the wrong next seed.

The implementation supports positive RND advancement, zero's unchanged state,
and negative integer seeds through 65535. `OregonRandomFraction` projects the
stored float into 32 fractional bits; sampled ranges scale that fraction without
64-bit arithmetic. Values below that precision and original floating-point
multiply/INT boundary rounding remain numeric exceptions. Weather currently uses
a 16-bit projection, and some existing gameplay choices still apply an 8-bit
projection/modulo. A correct RNG does not yet imply identical event decisions.

## Original evidence

`--rng-trace` in the original-core runner observes each RND entry/return, recording
argument, source line and five-byte before/after seeds. The original Virtu DLL,
firmware and game are unchanged. Frame logs, low-RAM records and all 648 existing
RAM/video snapshots remain byte-identical to the ordinary replay. The trace
contains **2,362 calls**: one negative seed operation and 2,361 positive calls.

MENU 1015 evaluates `RND(-(PEEK(78)+256*PEEK(79)))`. The recorded input word is
7, so the port starts fresh games with that canonical seed operation's result,
`6860830000`. This initialization matches the supplied run; alternative original
menu-input patterns have not been exhaustively compared.

MENU 6000/6010 places ten default names by drawing an index and probing forward
when occupied. It is not a Fisher–Yates shuffle. After ten draws the RNG state is
`806fc5089f`, and the four retained companions are Sara, Mary, Beth and John.
The leader replaces slot zero. Initialization then consumes snow and rain draws
before the first talk draw, matching original 29000/29004/1000 ordering. The
actual UZE reaches RNG state **`7c1a00ca79`** at the initial journey menu, exactly
matching the original. Initial water differs only by the existing Q8 truncation.

`tools/build_random_vectors.py` verifies the observed replay and generates
committed fixtures. It also executes the original ROM in isolated py65 instances
for 4,096 positive seed states and 512 negative integer seeds. These isolated
oracle instances set seed/argument RAM for a direct subroutine call; the TAS
observation run itself is never patched. Fixture generation requires a local
py65 source path, while ordinary builds/preflight require neither py65 nor BIOS.

`tools/verify_oregon_random.py` runs production C against those oracle cases and
replays the entire captured RNG stream without resetting between calls. All
2,362 transitions match byte for byte. Native daily tests also start from the
recorded RNG state before weather resolution: all **99** weather outcomes and
post-weather RNG states match the original, including variable call counts.
These checks establish the algorithm and recorded weather decisions, not the
full journey's ordering of calls.

## Persistence and compatibility

Party version 4 is **123 bytes**, retaining all prior offsets including the
five-byte stored float and initialization flag added by version 3. Version 4
appends the leg-entry month for seasonal event selection. Both executable stages carry
the complete record. The original byte-sized `rng` remains for the existing
hunting and raft adaptations; those minigames have not been switched to the new
generator in this pass.

Validated version-1 (105-byte) and version-2 (116-byte) checkpoints migrate with
zeroed new fields. A migrated mid-journey checkpoint has no original RNG history
to recover: its first primary random request initializes the canonical seed.
That preserves the party data but does not reconstruct an original random stream.
Version-3 records retain their RNG exactly on migration to version 4. Missing
leg-entry month defaults to the saved calendar month. Unknown versions and
malformed seed ranges remain rejected.

## Remaining differences and release

The live TAS comparison now matches default companions, exact post-setup RNG
state, initial commerce, route rows, first-day health/miles/food, road payment
and scoring on the same arrival state. Pass 61 also matches the first-river
date, food, inventory and RNG state, with a health error of 0.0013411. Pass 62 additionally matches the two early crossings and their connecting leg,
including all 912 original crossing-animation RNG transitions. Pass 63 replaces the trade byte/modulo draws and verifies the original trade
day on a continuous route to Fort Kearney. Trade floating-point rounding edges
and unobserved branches retain gaps. Pass 67 matches continuous observed-route
checkpoints through Oregon, final RNG `8025aadc99`, all four floats, guide
payment, Barlow and 1,798-point scoring. See `TAS_CONTINUOUS_ROUTE.md`,
`RIVER_GAMEPLAY.md` and `TRADE_GAMEPLAY.md`.
Several old helpers retain
projection/modulo behavior and the minigames retain their old random machinery.
A014/A020/A023/A027 remain open for those distinctions. Full journey equivalence
is still false. Original naming prompts/control mapping also remain adapted.

Clean build/preflight, source/ROM oracle checks, live setup comparison, both
legacy migrations, nonzero RNG handoffs, rest and raft/hunting/audio checks pass.
Reports: `oregon_random.json`, `daily_sim.json`, `daily_emulator.json`,
`party_raft_emulator.json` and `tas_accuracy/port_comparison.json` under
`tests/results/`.

The release now contains menu, journey and minigame programs within one padded
UZE. Current sizes/hash are in `DEVELOPMENT_STATUS.md`; all assets and both
embedded executables use packrom `dependency=`. Copy only `OREGON85.UZE` to SD.
Hardware is untested; raster/audio timing code is unchanged.
