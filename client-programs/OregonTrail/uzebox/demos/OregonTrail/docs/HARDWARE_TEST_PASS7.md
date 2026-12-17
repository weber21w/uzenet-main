# Pass 7: selectable real-scene renderer test

Pass 7 deliberately does not change the cycle-critical video renderer from pass 6.
The successful pass-6 build size was 32376 bytes program / 56 bytes SRAM.

## Build

The default is L0:

    cd demos/OregonTrail/default
    make clean && make

Any decoded original screen can be selected without changing C source:

    make clean && make SCENE=L5
    make clean && make SCENE=L17
    make clean && make SCENE=M0
    make clean && make SCENE=TS
    make clean && make SCENE=RIVER

Valid values are L0..L17, M0, TS, and RIVER.

Only one 7680-byte screen is embedded in flash at a time, so changing the scene
should leave the program size essentially unchanged.

## Boot path

1. Keep rendering disabled.
2. Initialize SD bus ownership.
3. Initialize / size SPI RAM.
4. Copy the selected 7680-byte screen from program flash to SPI RAM in 40-byte rows.
5. Write the two black speculative look-ahead bytes required by the renderer.
6. Read all 7680 bytes back, row by row, and compare them against the flash source.
7. Enable the 280x192 renderer only after the full comparison succeeds.

The full verification still needs only a 40-byte SRAM scratch row.

## Why compile-time scene selection first?

This keeps the first hardware test independent of filesystem parsing and SD file
loading. Once several scenes render stably on hardware, the embedded screen can be
removed and the exact same 7680-byte generated files can be loaded from SD into
SPI RAM at runtime. That will recover roughly 7.5 KiB of flash for game/audio code.
