# Passes 224–225: track map in SPI RAM, AI opponents, car-to-car contact

## Results (emulator, release build)

| Check | Result |
|---|---|
| 2 min race, player parked, 3 AI cars | AI cars at laps 4–5, no respawn loops |
| Sync edges over 7,800 frames | 0 errors (previously one 40-clock late edge per SFX trigger) |
| Frames without idle (dropped), 7,000 frames | 0 |
| Late camera/sprite prepares | 0 (`rcp_late_prepares`) |
| Music vs the Pass 224 build, 4 AI cars racing | bit-identical over 46 s (SFX disabled for the comparison) |
| Flash | 50,606 bytes text (map moved out of flash: 58.7K before Pass 224) |
| SRAM | `.data` 26 + `.bss` 1,500, `__bss_end` 0x1006, min SP 0x105C (86 bytes free) |
| NES physics equivalence (`tools/nes_equiv`) | 0 mismatches |
| Host race simulator, 2 min | all cars ≥ 3 laps, AI best laps 27.9–29.0 s |

## Pass 224: track map in SPI RAM

* The 16 KiB row-major map is no longer in flash. `tools/build_track_map_bin.py`
  writes `assets/track_map.bin`, which is appended to `RCPROAM.UZE` after the audio.
  The loader copies it to SPI RAM 0x000000, where the raster already streams it,
  and checks a 16-bit sum.
* Foreground reads go through `RcpMapRead()` (`rcproam_spimap.c`). This is the
  "better mechanism" than watching the scanline number. The gate waits until all
  of these hold:
  * the kernel is in its HSync phase;
  * no audio READ is left open across lines (`spiram_adpcm_spi_transaction_open`);
  * Timer1 says the whole transaction fits before the next HSync interrupt.

  Nothing in the raster or mixer changes.
* Each car keeps a 4×4-tile window of the map (`map_cache`). It is re-read only
  when the car crosses into a new tile origin.

## Pass 225 fixes found while bringing up the AI

1. **Race in the SPI gate.** The gate read `transaction_open` before reading
   Timer1. If the HSync ISR opened an audio READ between the two reads, a map read
   started inside the audio transaction and corrupted the music stream. This was
   latent in Pass 224 and became visible once the reads got faster. The flags are
   now sampled between two Timer1 reads, and the sample is discarded if the ISR
   ran in between.
2. **SPI budget.** The old estimate (140 + 24 clocks/byte) assumed an inlined
   transfer, but `xfer()` was a call costing about 38 clocks/byte. A 16-byte read
   ran into the ISR, and its last byte came back as the mixer's `SPDR`. Now the
   transfer is `always_inline` and the budget is 200 + 32 clocks/byte.
3. **One transaction per window.** `assets/track_map_quad.bin` (64 KiB at SPI
   0x010000) stores each tile with the three tiles below it. A 4×4 physics window
   is then 16 contiguous bytes, so one read replaces four.
4. **Frame order.** This mode publishes VSync as the fused visible frame ends.
   That leaves about 68 lines before the next frame. "Logic then prepare" had to
   fit both into those lines. With four cars it sometimes did not, and the raster
   dispatched through a half-built hot row (target 0, which resets the CPU). The
   loop now prepares the camera and sprites first (about 30 lines), using the
   state from the previous frame's logic. The logic gets the rest, and an overrun
   only drops a frame. Cost: one frame of input latency.
5. **`cli()` near HSync.** `M18AudioTriggerSfx` keeps interrupts off for about
   40 clocks. The kernel absorbs only about 5 clocks of ISR entry jitter, so an
   HSync edge came out 40 clocks late. All audio `cli()` sections now call
   `RcpWaitHsyncWindow()` first.
6. **SRAM.** The loader state (42 bytes) now lives in the RAM-tile area during
   boot instead of permanent `.bss`. Contact geometry and resolution are split
   into two non-inlined functions, which keeps them off the deepest stack path
   (game loop → contact → nudge → map read → HSync ISR).

## AI drivers (`rcp_ai.c`)

R.C. Pro-Am's opponents replayed per-section paths with a speed target and a
rubber band. Here an opponent *drives the same car as the player*: every frame
it produces pad input (left, right, gas) for `RcpCarUpdate()`. So opponents
slide, scrub off speed on grass, and bounce off walls with the player's exact
physics.

* **Racing line** (`tools/build_ai_line.py` → `assets/ai_line.c`):
  * a minimum-curvature path, at least 11 px from any non-road cell, with 237
    points;
  * per point, a corner speed and the room to the left and right (5 bytes per
    point, 1,185 bytes of flash).
* **Steering that understands the slide.** With the NES slip model, a steering
  impulse adds to heading and slip equally. So the direction of travel
  (heading − slip) only turns once slip reaches its limit (speed/2). The driver:
  * aims the direction of travel at a point up the line;
  * turns the aim error into a wanted slip, beyond the limit when the error is
    large (to rotate);
  * steers the actual slip toward it. Near zero error this unwinds the slide.

  Tuned in the host simulator: 28.5 s laps with 1.2% of frames off-road.
* **Personalities:**

  | Personality | Pace | Reactions | Line | Racecraft |
  |---|---|---|---|---|
  | Steady | Top 71 | 2-frame | Tidy | Never dives inside; tucks in behind |
  | Hothead | Top 75 | 2-frame | Wanders, slides more | Sends it |
  | Smooth | Top 74 | 1-frame | Holds the line | Catches slides |

* **Human touches:**
  * reaction time: decisions are held for a few frames;
  * a wandering lateral offset within the available room;
  * occasional lazy corrections that run wide or clip a kerb;
  * pulling out to pass on the side with room, or tucking in behind;
  * a rubber band of only a few speed units (−6 … +4), never a speed cheat.
* **Recovery.** A car that reaches no new line point for 2.5 s is put back on
  the line.
* **Progress and laps** (`RcpProgress`). These are shared by every car,
  including the player, ready for positions and a lap counter.

## Car-to-car contact (`rcp_contact.c`)

Each car is a capsule: two 4 px circles, 3 px ahead of and behind the centre on
its heading. When two capsules overlap:

* both cars are pushed apart along the contact normal, half each. The push is
  wall-safe (`RcpCarNudge`);
* the closing speed along the normal is exchanged with restitution ½ (equal
  masses);
* the part of the impulse along each car's direction of travel changes its
  speed. Rear-ending a slower car shoves it forward, and the hitter loses speed;
* the part across the direction of travel is a sideways shove through the NES
  recoil vector, so it decays like a wall bounce (capped at about 17 px);
* the impulse acting off-centre gives a yaw kick (r × J), and that rotation
  becomes slip.

What that means on the track:

| Contact | Effect |
|---|---|
| Rear-end | The car ahead is shoved forward; the hitter loses speed |
| Hit to the rear quarter | Spins the car (a PIT) |
| T-bone at the centre | Shoves the car sideways without spinning it |
| Side-by-side rubbing | Only nudges both cars |

Contacts involving the player play the long skid sound.

## Tools

* `tools/ai_sim/`: a host race simulator (`sim`), a single-car tuner (`tune`)
  and contact scenarios (`coltest`). They use the real C sources, the real map
  and the real surfaces. `render.py` draws traces on the track preview.
* `tools/validate_pass225_ai_contact.py`: structural checks plus the host race
  and contact tests.
* `RCP_TEST_FLAGS` in `default/Makefile`:
  * `-DRCP_TEST_PLAYER_AI`: the player is AI-driven (emulator soak test);
  * `-DRCP_TEST_NOSFX`: no sound effects (audio bit-exact comparison);
  * `-DRCP_TEST_NOAI` and `-DRCP_TEST_NOCOLLIDE`: switch off the AI or contact
    for bisecting.

## Known / next

* No race start countdown yet; START restarts the race. No position or lap HUD
  yet (the progress data is there).
* The line's corner speeds are all at the cap: with this physics, steering
  alone can hold every corner. Corner pace comes from slip, not from braking.
* The white car palette renders as an outline on the dark road (pre-existing).
* `validate_build_layout.py` checks that the project folder is named `RCProAm`.
