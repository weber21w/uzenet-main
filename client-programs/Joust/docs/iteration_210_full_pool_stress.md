# Full-pool renderer stress test, existing local build 80

`maxpool` exercises the production ROM's ordinary object admission, assembly
cell generation, tile allocation, pixel mixing and video scanout. It does not
raise the admission budget, preallocate slots or replace the compositor with a
test routine. The fixture injects synthetic gameplay object poses between the
normal game tick and view preparation, as the existing rendering fixtures do.
It is a rendering stress test, not a claim that this exact arrangement occurs
in normal gameplay.

Two mounted player birds and twelve separated eggs make many distinct
destination cells from relatively few source images. The fixture sweeps all
eight horizontal offsets, eight vertical offsets, three player flight frames
and both directions: 384 combinations, with 397 measured images over 800 video
fields. Enemy rotation continues normally. Both players must remain admitted.
Requests that cannot fit still pass through the normal whole-object rejection
and rollback path.

Fifteen measured images fill all **54 RAM tile slots**. At captured field 92,
independent decoding of the emitted source artwork finds exactly 54 distinct
destination cells with opaque sprite pixels, **zero background-patch cells**,
and VRAM references to every unique slot 0 through 53. The test fails if the
capture does not fill the pool, if cells alias, or if background patches inflate
this particular capture's count. Source/DAC reconstruction matches all 29,440
visible pixels. Packed score data is excluded from RAM tile counts; those VRAM
bytes are font data, not tile references.

Both SPI sample and synthesized audio paths pass:

| Measurement | SPI samples | Synthesized audio |
| --- | ---: | ---: |
| Fields | 800 | 800 |
| Measured compositions | 397 | 397 |
| Full-pool compositions | 15 | 15 |
| Slowest full-pool composition, cycles | 84,371 | 84,371 |
| Minimum full-pool lead before visible scanout, cycles | 35,438 | 35,438 |
| Peak stack use, bytes | 213 | 213 |
| Untouched stack guard, bytes | 52 | 52 |
| Deadline, sync, cadence, hold or tile-admission failures | 0 | 0 |

The lead is a conservative lower bound: the completion-to-first-visible-row
measurement subtracts a complete 1,820-cycle scanline because the emulator
reports the row after generating it. All fifteen full-pool completions must be
observed before their corresponding visible scanout. Video remains 60 Hz with
30 Hz composition.

The complete sixteen-scene SPI suite passes 6,820 fields, including the existing
heavy bird/effect tests. With the additional 800-field synth run, this pass
covers 7,620 fields. Full-pool occupancy and maximum CPU load remain separate
tests: sparse eggs fill the pool cheaply, while other scenes take more time
despite using fewer slots. This does not prove that every possible 54-tile
workload meets the deadline. Physical hardware has not been tested.

Run against a native build directory containing its ELF, HEX, generated
`video_config.h` and shadow `kernel/` directory:

```sh
python3 tools/check_native_video.py --emulator /tmp/joust-emulator \
  --build-dir /tmp/joust80-maxpool-spi --cases maxpool \
  --require-cadence --allow-deferred-birds
```

Add `--audio-backend 2` for synthesized audio. The default capture for `maxpool`
is field 92; other scenes retain field 120. The scenario is also in the default
suite. Evidence is in `default/native/iteration210-full-pool-build80/` and
`default/native/iteration210-verification.json`.

This change only adds host-side tests and documentation. The game, private
kernel, firmware, local build number and public release remain unchanged.
Tested build 80 ROM SHA-256:
`95d125015662a389922a601e3bcf57a65309925b09a21606b64d0f6903ad171d`.
