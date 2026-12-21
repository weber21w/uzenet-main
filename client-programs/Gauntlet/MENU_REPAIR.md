# Player count and pause screen

The player-count confirmation now plays NES sound `$26` from the frontend
SPI archive. The short cue finishes before leaving the screen, and holding
Start/A still waits for release. The typewriter and mouth repeat every 376
fields, measured at the ROM's `$c248` sound dispatch (first letters at frames
371, 747, 1123, 1499 and 1875). The title's existing 2,400-field attract demo
is unchanged. The chooser border extends downward by two tile rows; the
playable offline build still has two selectable player-count entries.

With passwords disabled, the stats screen has centered `>BACK<` and `QUIT`
choices. Left/right select, Start/A confirm, and B returns directly. Quit
returns to the title. The existing forty cache tiles hold the screen: one
blue border motif shares its closest existing tile to fit the added glyphs.
No extra static SRAM or larger pause asset is required. The password-enabled
asset remains available to isolated TAS builds as `PAUSE-TAS.DAT`.

On resume, `PauseScreen(0)` reconstructs and draws the world before fading it
in. Those new sprite cells must then be restored before `MonstersTick` borrows
their cache. The main loop now performs that restoration, just as it does at
the start of an ordinary gameplay update. Tiles still change only after a full
black frame.

`menu.S` implements the count cursor, repeating prompt, and pause navigation.
The normal BL5 package fits at **61,440 bytes**, with **3,895 bytes static SRAM**
and **201 bytes remaining for stack**. No flash margin remains. Frontend audio
adds 62 bytes to the external archive; `PAUSE.DAT` remains 3,840 bytes and is
included in the single-file UZE.

Checks:

- `check_count_menu.py`: actual AVR repetition, confirmation audio for both
  counts, held Start and release into character selection.
- `check_pause_black.py` and `check_pause_black.py 10`: three pause/resume
  cycles each on levels 1 and 11; full-black swaps, unchanged animation/font
  SPI data, restored sprite ownership, exact resumed HUD pixels, BACK/B and
  QUIT controls.
- `check_fixed_raster.py build/menu-repair/before`: all 16,184 protected raster,
  mixer and SPI bytes match, apart from permitted relocation operands.

Reports and the previous package are retained under `build/menu-repair/`;
only the existing `default/cuzebox.exe` was used. No new emulator executable
or publication was made.
