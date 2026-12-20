# Iteration 46 — one-RAM-tile live balls

Mode 13 allocates one RAM tile for every background tile cell touched by a
sprite. An arbitrary 8x8 ball can overlap four cells, so a 16-tile build could
show only about four widely separated balls.

The default hardware renderer now uses 7x7 live-ball art inside tile-aligned
8x8 sprite descriptors:

- four internal position variants per appearance: `(0,0)`, `(1,0)`, `(0,1)`,
  and `(1,1)`;
- descriptor coordinates are always multiples of eight;
- absolute position is quantized to the nearest of `0`, `1`, or the next tile
  boundary on each axis;
- maximum visual position error is three pixels;
- each full-size ball touches exactly one Mode 13 background cell and therefore
  consumes exactly one RAM tile;
- 16 RAM tiles can display the cue ball and all 15 object balls in one frame.

The reduced asset keeps eight spherical stripe orientations and four spot/number
orientations. The original 8x8 art is retained in
`mode13_ball_banks_hires.inc` and can be selected with:

```sh
make fidelity
```

The normal build uses the low-flicker renderer:

```sh
make clean && make balanced
```

Both pre-break static-rack patches are generated. The selected patch matches the
selected live-ball profile, preventing a visible size change at cue contact.

Generation and validation:

```sh
python3 tools/gen_low_flicker_ball_tiles.py --check
python3 tools/gen_static_rack_tiles.py --check
python3 tools/verify_ball_art.py
sh tools/run_host_tests.sh
```

The full-rack renderer test confirms that all 16 full-size balls fit a 16-tile
RAM budget with no rejected sprites.
