# Combined title, red ending figure and hardware SPI timing

The first screen now contains live Solo, Local Versus, UzeNet Online and
Controls selections. There is no separate Press Start gate. Root selections
are drawn over the title's central panel; text writes touch only their own
columns, preserving the stone figures. Returning from a subpage reloads the
same title. Button-hint footers and their unused strings are removed. The
Controls page remains available for instructions.

The ending woman uses a new adult figure based on the user's screenshot:
fuller proportions, a hand behind her head, black hair/outline, peach skin and
a red outfit. Her visible figure is now 21x56 on a 48x80 source canvas, keeping
the previous centre and foot baseline. The ending renderer now leaves her
horizontal orientation as drawn in the PNG rather than reflecting it. The
production palette is exactly `[1,0,3]`, so clothing uses the existing blood
red and cannot be folded into gray. Both ending poses contain identical pixels
but are stored separately for the loader's cumulative byte-size addressing.

Art used the **built-in imagegen tool**, followed by the existing game's
deterministic palette/size import pipeline. The full generated transparent
reference is `reference/generated/marianna-red-reference.png`; production
assets are `resources/gfx/marianna1.png` and `marianna2.png`. Import metadata
and the prompt are recorded in `build/ending-woman-red/import.json`.

For manual pixel corrections edit both production PNGs (currently identical),
keeping their 48x80 canvas. Use black #000000, skin #FFB691, red #FF0000 and
the transparency key #FF00DA. Normal build_sfa.py builds use these PNGs directly
and preserve edits. Running import_ending_woman.py explicitly recreates them
from the generated reference and overwrites manual changes. The sprite width
directory now matches the 48-pixel PNG canvases.

Prompt specification: create one adult rescued-woman pixel-art sprite based on
the far-right woman in the supplied screenshot, facing slightly left, one hand
behind her head and one arm down; healthy fuller proportions, black hair and
outline, pale warm skin, a red two-piece outfit and bare feet. Use only black,
peach `#FFB691` and red `#FF0000`, with transparency, no scene, text, extra poses,
gradients or antialiasing; design for a 24x56 logical grid. The reference and
generated original remain preserved.

This does **not** create a seventeenth framebuffer color. Purple slot 8 is
still used by Drax's robe and every fighting background (including stonework,
sky and snake coils). Changing the ending outfit removes its dependence on
purple or gray; reclaiming purple elsewhere requires further art remapping.

The scanout had two 16-clock command/address intervals and read the previous
receive latch after starting the next transfer. It now adds one clock to each
of those header intervals and performs IN before OUT in the packed-pixel loop.
The read is 17 clocks after the preceding OUT; data OUTs remain 18 clocks apart.
The UART error piece is reduced from 12 to 10 constant clocks, absorbing the
two header clocks without moving DAC writes, CS boundaries or HSYNC.
Its status register is dead before the transmit piece reloads it.

`tools/audit_spi_scanout.py` checks the linked instructions with a strict
17-clock device. All 36 cases pass: both buffers, three camera anchors and six
UART traffic/flow/error variants, covering 4,608 rows and 737,280 pixels. All
command/address bytes are timed; reads, writes and CS release must wait for
completion. Pixel values, full DAC/HSYNC cycle traces and SPI payloads match
the saved preceding ROM. Evidence is `build/spi-17-scanout-audit.json`.
The general linear-scanout checker now also requires 17 clocks for current
code; its 16-clock mode exists only to read historical baselines.

Foreground graphics already retain 17-clock headers/writes and 18-clock reads;
the generic audio transfers retain their existing guarded timings. SD transfers
poll SPIF. Physical hardware has not been tested, and no full gameplay or online
regression suite was rerun for this local revision.

The sound directory is relocated after the mixer's aligned program-memory
planes, retaining its bytes and LPM access. This avoids an extra 512-byte
alignment page after enlarging MenuText. Flash is 61,438/61,440 bytes, static
SRAM 3,601/4,096 and SPI reservations 131,033/131,072 (39 bytes free).

The first version of this asset revision incorrectly shared the duplicate
Mariana pose in the data bank while the AVR loader still summed all preceding
pose sizes. Every subsequent frame was addressed 412 bytes too far forward,
explaining the broken victory pose and many fighting poses. Contiguous storage
is restored, and prepare_layout.py rejects gaps or shared offsets. The SPI
timing code is unchanged by this correction. The linked actor preparation check
passes 2,400 cases, and a fresh controlled AVR ending capture shows the hero
correctly. Evidence and the preceding broken build are in
`build/ending-proportion-fix`; this is not a full gameplay regression.

`build/title-ending-preview` contains actual AVR captures of the combined menu
and a controlled victory portrait. The rebuilt ROM is `default/BARBARIN.UZE`.
This revision is local; public build 20 is unchanged.

Both boss ending messages now use centered white text with a one-pixel black
outline and transparent surroundings. The former opaque blue rectangle is
removed. `tools/build_ending_text.py` keeps the original font and wording;
the 704-byte runtime bitmap stores white (7), outline (0), and transparent (8)
codes. DrawEndingText reads the clean stage row and merges these codes in the
existing 107-byte line buffer, using bytes 48..95 for the source text. It does
not borrow either fighter cache or allocate another SRAM buffer. The text
bank address uses 16 bits because this region is wholly below 65536. SPI RAM
use is unchanged. Focused win/loss AVR captures and the font/outline/asset
check are saved in `build/ending-text-white`.
