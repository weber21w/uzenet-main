# Iteration 31 status

Adds the Uzebox asset manifest layer on top of the desktop backend stub.

## Added

- `uzebox/joust_uzebox_assets.h`
- `uzebox/joust_uzebox_assets.c`
- Manifest entries for background/static tiles:
  - empty
  - platform
  - dissolving platform
  - bridge
  - lava
  - HUD text
  - message text
  - spawn-highlight platform
  - burned bridge gap
- Manifest entries for sprite assets:
  - player birds/riders
  - bounder/hunter/shadow-lord birds
  - enemy riders
  - eggs/hatching eggs/egg riders
  - pterry
  - troll
  - player explosion
  - platform dissolve particle
  - score popup
- Tile bank IDs for future graphics packing:
  - background
  - actors
  - riders/eggs
  - large/effects
  - HUD
- Palette slot IDs for later Uzebox graphics conversion.
- Sprite asset metadata:
  - stable source sprite ID
  - view tile range
  - output tile bank
  - output tile start
  - frame stride
  - 8x8 cell dimensions
  - palette slot
  - asset flags
- Manifest-backed sprite-tile mapping using both `sprite_id` and `tile_id`, so ambiguous view tile IDs such as rider/shadow-lord ranges resolve correctly.
- `tile_bank` added to emitted `JoustUzeboxSprite` cells.
- Manifest validation test checking table counts, core dimensions, bank IDs, range overlap, and tile range overflow.

## Build/test

```sh
make clean && make test
make && ./joust7800_port
```

Output:

```text
gameplay tests passed
P0 state=04 x=46 y=A0 score=000000 lives=04
```

## Notes

This still does not add AVR video-mode code. It gives the future Uzebox renderer a stable graphics allocation contract, so converted artwork can be packed into predictable 8x8 tile banks without changing gameplay or the neutral view layer.
