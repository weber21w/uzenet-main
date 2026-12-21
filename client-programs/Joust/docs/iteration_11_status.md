# Iteration 11 Status

Focus: render-list / display-list preparation while keeping video hardware stubbed.

## Added

- `src/render.c` with a portable version of the original display preparation path:
  - `UpdateDLWithBackgroundSprites()`
  - `DisplayRoutineInit()`
  - `CommitRenderListToDisplayLists()`
- Working display-list pointer initialization from `DisplayListLoLUT` / `DisplayListHiLUT`.
- Background DL object initialization from the original background sprite tables.
- HUD/message character DL object initialization.
- Render-list creation order matching the original high-level ordering:
  - birds 9..0
  - rider-on-bird overlays
  - pterodactyls
  - eggs/riders
  - player death explosions
  - platform dissolve particles
  - troll
- Render-list slice insertion using the original 8-pixel-zone slicing behavior.
- Render-list commit into RAM DL objects.
- Final DLL pointer storage update after sprite and score-popup insertion.
- Missing render-related tables:
  - bird walk/spawn/animation gfx offset LUTs
  - pterry palette+width LUT
  - display-list base pointer LUTs
  - background sprite DL setup LUTs
  - HUD/message character object DL setup LUTs

## Still stubbed / incomplete

- Real MARIA rendering is still not implemented; this pass only writes the same RAM-side DL/render-list structures.
- Graphics data itself is still represented only by pointer bytes, not decoded into pixels.
- Title-screen display-list setup remains mostly out of scope.
- Some non-gameplay visual details such as the Easter egg display payload are still skeletal.

## Build check

```sh
make clean && make
./joust7800_port
```

