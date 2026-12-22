# Build 165 gameplay lookup tables in assembly

The native build links the tables from `tools/native_game_tables_avr.S`.
Each table has its own flash section, keeping the linker's existing garbage
collection of unused tables. The background initialization, spawn destination,
and wave bank checks read this assembly. `src/tables.c` supplies the independent
portable reference and is excluded from the native AVR compile.

All 89 assembled lookup tables match the AVR C reference byte for byte.
The single padded `default/JOUST78.UZE` differs from build 164 at five
offsets. One is the Room compatibility byte and four are the updated
program CRC in the header. Both offline HEX profiles are byte-identical to
build 164. The 60,548-byte program leaves 892 bytes free before the appended
payload. The build keeps 60 Hz video, 62 RAM tiles, and the 176-byte stack
reserve. CUEX tests use the 16-byte stack guard.

The sample-enabled ROM has no compiled C files from `src/`. The game and
private kernel still compile C elsewhere. Both Room peers need build 165.
The published version remains 147.

See `default/native/iteration295-verification.json` for verification.
