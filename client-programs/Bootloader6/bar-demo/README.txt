Experimental game-supplied loading bar
======================================
This is a working native preview and a measured bootloader candidate.
It is NOT enabled in either shipped bootloader: the separate candidate adds
168 bytes to the normal build and occupies 4022 bytes (74 free), without page
status. No bootloader HEX containing this feature is generated. The fixed
bootlib ABI remains unchanged. BARDEMO.UZE runs as an ordinary application.

Build with make here; copy build/BARDEMO.UZE to an SD card alongside the
existing UZENET.UZE resource/editor. The application probes for >=128 KiB
SPI RAM, publishes a description at 0x1FF00 through actual SPI transfers,
and calls the same bar.s and Graphics_Progress code as the candidate. It
uses the actual BL6 scanline renderer. The animated progress is a preview,
not a ROM download or flash operation. Missing SPI RAM displays NO SPI RAM.

Controls
--------
A cycles diagonal stripes, dots and solid fill.
B cycles height from 1 through 8 pixels.
Shoulder L/R moves the bar between character rows 19..23.
Start pauses/resumes progress. It starts paused at half full.
Up/Down changes the completed width by one six-pixel cell.
The candidate reader itself accepts all 24 character rows.

Game interface (experimental)
-----------------------------
include/uzenet_bar.h provides UzenetPrepareLoadingBar(row, height,
foreground, background, filled[8], empty[8]). Row is 0..23 (vertical position
in 8-pixel units); height is 1..8. Patterns use bits 7..2 for six horizontal
pixels, repeated across the 228-pixel width. Colors are Uzebox RGB332:
red bits 2..0, green 5..3, blue 7..6. One palette pair is shared by the bar.

The game must first detect >=128 KiB SPI RAM and initialize the shared SPI
bus/SD card. This publishing helper does not detect RAM or verify a write;
its return value only indicates valid arguments. No interrupt routine may
access SPI during publication. The helper sets sequential RAM mode and
leaves both chips deselected at the SD-compatible SPI clock. It invalidates
the old marker, writes the payload, then publishes the marker last.

Call immediately before an ordinary SD Bootld_Request
handoff. Normal game UART draining/9600-baud handoff requirements still apply.
Production BL6 currently ignores this mailbox; use BARDEMO.UZE for preview.

Reserved region: 0x1FF00..0x1FFFF, the final 256 bytes of 128 KiB SPI RAM.
Only the first 29 bytes are currently used:
  +0..1:   ASCII BR marker (no version field).
  +2:      Character row, 0..23.
  +3..4:   Foreground and background RGB332.
  +5..12:  Filled 6x8 pattern.
  +13..20: Empty 6x8 pattern.
  +21..28: Eight packed scanline palette indices.
The game helper encodes height into the patterns and line indices: pair FF
within the height, pair 00 for the unused rows. No height parser is needed
in the bootloader. Outside-height pattern rows are zero. Custom patterns
can include rails, stippling and stripes, with no new rasterizer branches.

Candidate integration
---------------------
Only bootlib handoffs arm the reader. It runs once, immediately before the
first SD/direct-flash or network-install progress update. The reader checks
the marker and row, copies bounded graphics data into internal SRAM, and
clears the first marker byte. Missing RAM (floating 00/FF), no marker or an
invalid row leaves the normal red/white progress track. The game is
responsible for detecting capacity before publishing. No SPI transactions
occur in HSYNC, and ROM staging/probing does not overlap the reserved tail.

Both patterns occupy RAM tiles 123/124. The joypad state moves into a later
BSS section in this candidate to keep the UART ring and SD sector buffer
aligned. The candidate uses 3144 static SRAM bytes, six more than production.
Loading the normal theme restores the standard one-line bar and position.
Progress still advances after verified sectors or server-confirmed windows.

make -C ../default measure-bar creates default/bar-candidate.elf with its
text relocated to EF00 for instruction models. Its vectors are relocated
too: this is NOT a bootable firmware and must never be converted to HEX.
Its .text is 3886 bytes plus .tile 24 and .prog 112: 4022 total. A separate
test link at F000 passes the fixed-layout check, but the measure-bar output
remains relocated and must not be flashed. The normal build uses 3854 bytes,
with 242 bytes free; status-fit uses 4076, with 20 bytes free. This bar candidate
does not include page status. Combining the two still requires more savings
or an explicit feature tradeoff.

Verification
------------
python3 check_native.py boots the demo through production BL6 on a disposable
emulated card. It checks actual SPI memory, consumed marker, RAM patterns,
colors, height/position and progress widths, and captures PNGs. It injects
controller input only; no display or SPI memory is patched by the test.
This is a native application preview, not an end-to-end custom bootloader
flash. Validation reports and screenshots are in build/emulator/.

python3 ../tools/check_spiram.py ../default/bar-candidate.elf checks every
row/height and progress width, unchanged staging bytes and registers,
one-shot behavior, absent RAM and invalid descriptors. check_handoff.py
checks cold boots and SD/network handoffs through the relocated candidate;
check_upload.py verifies bar retention through SD and UART programming,
including staged payload integrity, plus the existing transfer checks.
check_font.py also checks SD-theme success/failure flags: clearing the optional
bar patterns must not turn a successful font load into an apparent failure.
The shared video instruction model confirms unchanged raster/HSYNC timing.
Production firmware is separately checked for its fixed BL5 entry points.
make -C ../default check-bar rebuilds and runs all three candidate models.
Physical SPI RAM, SD-card and TV validation remains outstanding.
