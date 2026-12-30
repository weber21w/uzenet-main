# Pass 31: Build handedness, portal ordering, and full test loadout

- The Duke/Build map conversion now reflects source Y coordinates. Build uses +Y south/down and clockwise-positive angles; UzeDuke's inherited Doom movement/view math uses +Y north/up and counter-clockwise-positive angles. Starts, walls, bounding boxes and SE7 transporter endpoints are transformed together, and APLAYER angles are negated during packing. This fixes the whole E1L1 layout appearing mirrored without adding AVR runtime math.
- Because a Y reflection reverses polygon winding, the Build front-face test changes sign when `BUILD_COORD_Y_FLIPPED` is present.
- The Build portal renderer now carries the near depth of each pending portal and selects the nearest pending sector first. The existing per-column hidden-line aperture assumes near-to-far consumption; the old DFS could dive into a farther branch and consume columns before nearer geometry was rendered, especially after entering E1L1's connected main area through sector 259.
- `BuildRenderItem` grows from 4 to 6 bytes. With the 24-entry pending queue this is 48 bytes more SRAM; no map geometry bytes are added.
- The E1L1 test target now defaults to `TEST_LOADOUT=1`: all four currently implemented weapons are owned with ammo at their existing maxima (50 shells, 20 rockets, 100 cells, 200 bullets). Set `TEST_LOADOUT=0` to restore normal spawn ammo. Doom regression map targets default to `TEST_LOADOUT=0`.
- E1L1 static map/start/transporter data remains 10,349 bytes; shared projection/trig tables remain 547 bytes.
