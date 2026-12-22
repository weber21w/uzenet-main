# Background detail: local build 56

Adopts the approved combination: A's selective light-olive facets on ledges,
B's richer sampled texture on the base. Existing gray spawn caps and repeating
bridge strips are retained to preserve compact animation recipes. Four newly
introduced gray pixels were omitted so native spawn tinting continues to affect
only the original pad cap. No transparent/opaque coverage, platform outline,
collision data, gameplay palette, title, font, bird art or lava was changed.

The offline atlas in assets/joust_background_details.json records 1,263 color
changes as (original object X, Y, old ink, new ink). Normal builds require only
that JSON, not the SNES ROM/core/captures. joust_background_details.shade_pixel
changes a pixel only if its original ink matches the recorded ink, preserving
spawn tint variants. joust_rom_graphics.paint applies the optional atlas at
canonical object coordinates before placing shifted objects, so shaking artwork
moves with its texture. Raw 7800 reference decoding remains the default for
paint; production scenery explicitly opts in. The full production scene builder
also applies it to all bridge/spawn variants. Native video reference checks
compare against the decorated source; original 7800 reference tools stay raw.

The asset generator's logical staging bank expands from 224 to 240 slots to
hold the intermediate scenery variants. This staging capacity is not the
runtime flash tile count and adds no SRAM. Deduplication and omission of hidden
HUD-area art keep the native background bank at 112 of its 128 flash slots.
The longer source remap adds just 10 linked bytes after alignment. Runtime
animation tables and patch code need no format or logic change.

Program: 60,606 bytes, 834 application bytes free. Fixed SRAM: 2,288 bytes.
49 RAM tiles and 240 stack bytes, unchanged from build 55. Same one-file UZE
layout, 185,756 bytes, with the unchanged 123,804-byte sample pack at offset
61,952. SPI RAM and SD metadata remain spiram=2 and sd=fast.

Validation: 14 video scenes at 300 fields each, including crowded, offset,
landing, hazard, spawn, pause-menu, priority and title coverage. Zero pixel
mismatches, bad sync frames, compositor overruns or cadence failures. 60 Hz video
and 30 Hz logic/composition retained. Minimum untouched stack guard: 54 bytes.
Asset validation passes. The generator verifies all compact bridge patterns and
requires an exact compact recipe for every emitted animated variant. An
additional 97 raw/decorated full-scene comparisons cover both bridges at all
31 positions, twelve spawn pad states and 22 shifted-platform states, verifying
identical opacity and preserved gray caps. No fresh paired-network test was run;
network/gameplay code is unchanged except the local development compatibility ID.

All 47 kernel source hashes match iteration 165. ELF/HEX comparison against
archived build 55 confirms all title compressed bytes, title palette, border
art/cycle and gameplay palette are identical. All 84 logical font, lava and
legacy UI tile images are unchanged, independent of moved native indices.
Source provenance includes the new atlas, shader and decorated scenery builder.

ROM SHA256: 8212a106362efc719feefb9836d44e1e596e4787e15749a67a692366abfa12c0.
Source provenance: 49485d86dcafeb361d01d64a7b71419f59628d8715ff6eb6b919c79720b06802.
Report: default/native/iteration185-verification.json.
Archive: default/native/iteration185-build56/.
Actual emulator image: default/native/iteration185-build56/normal_preview.png.
Future source release archives must include assets/joust_background_details.json,
assets/snes_font_adapted.json and assets_png/joust_title_textured.png.

Published to UzeNet as v1 development build 56, replacing public build 50.
Previous release history is retained. Public catalog and ROM download hashes
match the verified local binary. No firmware/browser deployment or service
restart was performed. Release: https://uzenet.us/downloads/joust-v1-development-build56/
