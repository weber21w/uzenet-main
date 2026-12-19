BL6 Theme Editor
================
Build both the bootloader and editor with make -C ../default, or build this
application alone with make here. Install the matching BL6 firmware and copy
build/UZENET.UZE to the SD root with that exact name. Select BL6 Theme Editor
in the loader. The utility remains in the list but does not interfere with
automatic flashing when the card also contains exactly one game.

The editor uses the actual BL6 228x192 renderer, 6x8 font, sixteen sample ROM
rows, solid selection bar, sample IKD icon/details and progress track. The
editing panel replaces the lower details area; Start hides it for a full
preview. Fonts, colors and scanline assignments update live. No SPI RAM is
needed. Three built-in fonts are available: Classic BL5 (the original),
Terminal (a lighter 5x7 design) and Bold (a heavier Terminal variant). All
include uppercase, lowercase, digits and punctuation in the same 6x8 cells.
An existing custom font is loaded unchanged and labeled CUSTOM (SD).
This version selects complete fonts; it does not include a glyph editor.

Controls
--------
Start: toggle editing/full preview.
Select: cycle COLORS, LINES and FONTS pages.
D-pad Up/Down: select a field on COLORS or LINES.
D-pad Left/Right: change its value or font; holding repeats after a delay.
A: switch text/background colors on COLORS or LINES; run a menu action.
B: undo/redo the last font, color or range edit (including a custom font).
X: save the theme and verify both sectors by reading them back.
Y: open/close actions (Save, Reload, Default Colors, Save + Return to Loader).
Shoulder L/R: move the sample ROM highlight. In full preview, Up/Down also
move it. X also saves from full preview and returns to the controls.

COLORS edits text/background palette slots 0..14 and individual red (0..7),
green (0..7) and blue (0..3) components. Slot 1 controls the solid ROM bar's
text/background. LINES chooses an inclusive first/last scanline and changes
the text or background palette index across that range. Changing one keeps
the other intact. FONTS cycles the three choices with Left/Right and shows
uppercase, lowercase and digit samples. The ROM list previews the same font.
Use Start to inspect changes hidden behind the controls.
Slot 15 and scanline 191 remain reserved for BL6's red/white progress track.
The controls themselves use this reserved pair so they stay readable without
changing any editable palette slot or the saved theme.

Saving
------
The build uses packrom dependency= to produce one UZENET.UZE; its generated
icon/properties and font resource are build inputs only. No separate runtime
data file is required. The file contains a standard 512-byte UZE header, the editor executable
padded to 60 KiB, and two theme sectors at file offset 0xF200 (sector 121).
Only those two existing SD sectors are written. The executable/header/CRC,
file size/FAT allocation and last 40 reserved resource bytes remain unchanged.
The chosen font is saved as 760 raw glyph bytes in the existing resource;
no font ID, resource-format change or extra bootloader code is needed.
Changing a font preserves all colors; color edits preserve the font.
The editor uses bootlib's FS_Write_Sector and reads back each write.
Save + Return enters the loader directly so the saved theme can be inspected.
Reload restores the saved font and colors and clears the one-step undo.

A save is two sector writes, not a journaled transaction. Keep power on while
saving. Copying a freshly built UZENET.UZE over an edited file replaces its
theme with the defaults; retain the 1024-byte tail when replacing the editor
program if you want to keep an existing theme.

SD errors 1..7 are bootlib/card initialization or transfer failures.
20: UZENET.UZE was not found.
21: wrong file size or invalid start cluster.
22: invalid UZE header, target, executable size or dependency size.
23: truncated FAT chain while seeking/advancing.
24: written bytes did not match the readback.
Unsaved edits remain unsaved after a failed save. The editor never creates a missing file
or resizes/reallocates an existing one. Restore the packaged file if needed.

Build and validation
--------------------
Application code is linked below 0xF000 and cannot occupy BL6's boot region.
It shares BL6's video/HSYNC sources and uses standard bootlib from the parent
Uzebox kernel. make_start.py adapts BL6's hardware setup for application
vectors; it clears only application BSS, preserving the startup stack.
Constants live in program memory; pack_theme.py checks the program and SRAM
budgets before generating the UZE. The application uses 3581 static SRAM
bytes, leaving 483 bytes below BL6's reserved area for the stack. Reload
stages its first sector in the 760-byte undo buffer instead of on the stack,
then commits the resource only after both sector reads succeed. Reload
discards undo once it starts reading the theme, including a failed read.
The font bank is linked after code to keep the timed vector jumps in range.
See assets/FONTS.txt for font sources and license notices.

python3 check_native.py runs a disposable emulated card under build/emulator.
It uses controller input, reads state, saves screenshots and verifies live
palette/range edits, all three fonts, cycling, custom-font undo, reload,
save/readback, unchanged executable/padding/reserved bytes, invalid-target
rejection, BL6 handoff with the saved font/colors and reset persistence.
It does not inject application CPU or display state. Physical SD-card and
television testing remains outstanding.

The browser preview uses BL6's updated title columns 1..32 and sample ETA
suffixes at columns 33..37. Those are static layout examples, not downloads.
Small games show +~ 3s; SFA2 shows +~16m, matching the server's provisional
50000 B/s installation estimate for the current 45.1 MB combined package.
