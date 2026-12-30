# UzeSWOS Pass 24N — pre-TeamDb formation recursion fix

The Pass 24M EEPROM trap stopped at checkpoint `0x62`.  Checkpoint `0x60`
is immediately before `placePlayer(0)`, `0x61` before `placePlayer(1)`, and
`0x62` before `placePlayer(2)`.  Therefore the failure occurred while placing
field player 1.

The cause was an AVR-only fallback recursion:

    placePlayer(1)
      -> baseFormation(role=1)
      -> tacticTarget(...)
      -> TeamDb_MatchReady()==0
      -> baseFormation(role=1)
      -> ...

This is reached in the normal full build too, because `main()` intentionally
calls `SWOS_Init()` once to draw the pre-match frame before
`TeamDb_InitPreMatch()` / `TeamDb_LoadSelected()`.  At that point
`matchReady` must be zero.

The recursion consumes the downward-growing AVR stack until it overwrites
static SRAM.  That accounts for the corrupted TeamDb readiness bytes,
framebuffer/sprite garbage, harsh audio, UART-register writes, and resets.
The later nonzero `matchReady` value can even terminate the recursion after
memory has already been destroyed, which is why some diagnostic builds
appeared to continue with garbage rather than resetting immediately.

## Fix

A new `fallbackFormation()` reads the original ROM 4-4-2 coordinates directly.
Both `baseFormation()` and `tacticTarget()` use this helper whenever the TeamDb
match/tactic cache is unavailable.  There is no call from the fallback path
back into `tacticTarget()`.

When TeamDb is loaded, `baseFormation()` still uses the selected SWOS tactic
for restart/kickoff positioning, so normal match behavior is unchanged.

## Tests

First verify the no-TeamDb control path:

    cd UzeSWOS/default
    make clean && make UZESWOS_ASSET_STAGE=1

It should now run continuously with the Stage-1 flat fallback field / marker
rendering without buzzing or corrupting SRAM.

Then test the normal full asset build:

    make clean && make

The archive root is `UzeSWOS/` as requested.
