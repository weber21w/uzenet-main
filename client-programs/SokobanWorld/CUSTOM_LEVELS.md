# Sokoban World SD data and custom levels

`SOKOWRLD.DAT` is the 29,184-byte build-time dependency image. `packrom` appends
it after the fixed 60 KiB program area inside `SOKOWRLD.UZE`; only
`SOKOWRLD.UZE` needs to be copied to the SD card. At runtime the game opens its
own UZE with Petit FatFs and accesses dependency byte 0 at file offset 61,952.

Format v3 is 29,184 bytes and contains all SD-backed game data:

- sector 0: `SOKOEDIT` header
- Episode 1 stock levels: 50 x 113-byte packed records (read-only)
- Episode 2 stock levels: 50 x 113-byte packed records (read-only)
- Episode 1 solution index + solution stream (read-only)
- Episode 2 solution index + solution stream (read-only)
- 52 custom 128-byte level slots (writable), four per 512-byte sector

Both original map packs and both original solution/demo streams remain in `data/`
as build-time source inputs, but are no longer compiled into AVR flash.
Stock levels are decoded directly from SD one packed 8-byte row at a time; normal
stock-level loading does not consume persistent `ram_tiles[]` scratch.

Each solution pack has a 51-entry little-endian 16-bit offset table. A selected
solution is loaded completely into scratch RAM before it is played/scanned; the
largest shipped solution is below 256 bytes, so gameplay does not continually
read the SD card while executing solution moves.

### Mode 3 RAM-tile scratch

SD/PFF scratch that lives in `ram_tiles[]` is explicitly reserved with
`SetUserRamTilesCount()` for the lifetime in which it must survive VSync sprite
processing. The live editor map is kept in the same packed 112-byte format as
the level records at RAM-tile byte offset 512; editor/test mode reserves the
first 10 of 30 RAM tiles, leaving 20 available to sprite compositing.

## Episode selection

NEW GAME and CONTINUE now open a runtime EPISODE 1 / EPISODE 2 selector. The
selected episode controls stock level loading, SOLVE, attract demos, optimum
move/push calculation, and the corresponding EEPROM completion/par region.
Episode 1 retains the original ending; Episode 2 returns to level selection after
its final level as the old separately compiled Episode 2 did.

## Custom slots and editor

A custom slot contains a validity byte, record version, tileset, music number,
reserved par fields, an eight-character generated name, and the same 14x8
packed-nibble map representation used by the stock levels.

Petit FatFs writes are complete 512-byte read/modify/write cycles inside the
appended UZE dependency. Normal `make` refreshes the build-time dependency image
from the stock `.inc` sources before packing a new UZE. An already-installed UZE
keeps its authored custom slots until that UZE file is replaced. To deliberately
clear the build-time custom image:

    make reset-custom-data

Main menu -> EDITOR uses the same UzeVBP-timed mouse reader as gameplay.
Right-click opens the floating toolbox; brush names are direct one-click choices,
and GFX/MUSIC/TOOL/SLOT have visible controls. PAINT edits one cell per click;
RECT uses an anchor click plus a second click to fill a flashing-preview rectangle.
Test uses normal game logic, and Save requires one player, at least one crate, and
equal crate/target counts.

Main menu -> CUSTOM plays saved slots. Empty slots reject selection.

## Editor controls (Pass 11)

The floating toolbox is mouse-driven. Right-click from the board opens it; clicking
one of the seven brush names selects that brush and immediately closes the toolbox,
so brush changes take only two clicks total. GFX, MUSIC, TOOL, and SLOT now have
visible `L`/`R` controls. MUSIC `DEF` follows the selected GFX's normal track; values
1 through 5 select an explicit track and are stored independently in the custom
level record.

TOOL has `PAINT` and `RECT` modes. In RECT mode, the first board click anchors one
corner. Moving the pointer shows a flashing checkerboard preview of the inclusive
rectangle using the current brush; the second click fills it. Right-click while a
rectangle is pending cancels it without modifying the map. PLAYER is intentionally
paint-only because a rectangle cannot contain multiple player starts.

SNES L/R shoulder buttons still cycle brushes directly on the board, now wrapping
at both ends. A paints/anchors/commits with the current tool, and Start opens the
toolbox.

### Pass 13 editor input

The editor palette is fully operable from either joypad or mouse. Up/Down selects
rows; Left/Right changes GFX, MUSIC, TOOL, and SLOT; the same options expose
clickable `<` and `>` glyphs. A/Start activates the highlighted row. The palette
opens on the current brush because brush changes are the most common operation.

`TOOL=RECT` is a two-click rectangle fill: the first click/A anchors a corner,
the moving cursor shows a flashing checkerboard preview, and the second click/A
commits the inclusive rectangle. TEST is intentionally less strict than SAVE so
partially constructed levels can be play-tested; Start/Select/right-click exits.
