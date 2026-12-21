# In-game Back/Quit menu

Press Start during a fight to open PAUSED, BACK and QUIT. Up/Down changes the
selection; B or Start confirms. Y returns to play directly. Back is selected
initially. Confirmation waits for B, Start and Y to be released before combat
can resume, so closing the menu cannot attack or trigger test decapitation.
Quit returns to mode selection and consumes the confirmation button.

Either controller may open the menu in local versus. The controller that
opens it controls the selection; simultaneous Start presses choose player 1.
Solo uses controller 1. Start+Select retains its join/leave function.

UzeNet carries Start and Y in the existing canonical input exchange. Both
consoles freeze combat and show the same selection. Back resumes both; Quit
closes the session and returns both to mode selection. Menu changes settle
through the existing prediction/repair protocol before display. Canonical
menu state and previous button samples participate in checksums and rollback;
the local display marker does not. The eight 256-byte slots now save 138 bytes
each: 132 game bytes, one scene byte, two blade levels and three menu bytes.

The original battle framebuffer stays intact while the other framebuffer
shows the menu. Back swaps the untouched battle image into view, then marks
the menu buffer for repair on its next use. Clean background, permanent blood,
floor backup and camera remain intact. Neither opening nor closing the menu
advances original combat. Music continues while paused. UART cancellation now
services audio during each video-field wait, including the reset fallback.

The shared 3x5 font and text labels use 487 resident SPI bytes in the existing
gap after the blood-floor backup. They are loaded once at boot. Drawing borrows
fighter A's cache and invalidates its ID so later combat reloads the pose.
There is no additional framebuffer or SD access during menu drawing. The packed
sound-bank file offset includes this new pool; all pre-existing graphics,
poses, animation programs, sound effects and music are byte-identical.

The AVR pause and CRC kernels occupy the unused 152-byte tails of two mixer
lookup planes. Their valid first 360 bytes and all 90 ADPCM2 states are unchanged;
valid decoder transitions cannot reach the code tails. The mixer remains
240 cycles. Small menu routines fill pre-mixer alignment padding and are
explicitly word-aligned. Static menu state adds four SRAM bytes.

Current local budget: 61,354 / 61,440 flash bytes, 3,621 / 4,096 static SRAM
bytes, and 130,928 / 131,072 reserved SPI bytes. This leaves 86 flash bytes,
475 bytes for the stack, and 144 unallocated SPI bytes. The frontend pool is
at 128408..128894; rollback storage remains 129024..131071.

Validation uses the linked AVR kernels, the actual packed ROM in CUzeBox,
host sanitizer tests and a private two-console UzeNet room. `make check-pause`
checks menu decisions, CRC, all eight snapshot slots and packed asset integrity.
`tests/check_pause_native.py` exercises local Back/Quit and exact frame/state
restoration. `tests/check_network_room.py --emulator LINUX_PATH --pause` checks
shared ownership, frozen gameplay, Back, release handling and Quit on both
consoles. `build/pause-summary.json` records the exact ROM hash and evidence.
The final ROM passes 113 gameplay/render fixtures, all 24 effect waveforms,
13,312 pause-kernel cases, 1,024 CRC cases and 512 snapshot transfers. The
two-console run passes five settled checks over 320 updates plus shared
Back/Quit, with zero music underruns. The full gameplay/menu run leaves 169
stack bytes untouched; local pause reports zero raster misses.
These are emulator checks; physical hardware has not been tested. The menu is
included in [development build 19](release19.md).
