# Initial aiming-camera revision (historical)

For current controls and the wider manual view, see [MANUAL_VIEW.md](MANUAL_VIEW.md).
The measurements below record the earlier automatic-camera revision.

The view now settles sideways as the player changes aiming direction. This is
an off-axis camera translation with the middle of the table held approximately
in place: the far side moves one way and the near rail moves the other. Ball
positions, pockets, shadows and aiming guides use the same projection. HUD,
menus and English indicators stay fixed on screen.

The view has nine small camera positions. It eases by at most one position per
six video fields and uses a two-position target dead band, so small aim
corrections do not repeatedly rock it. The camera holds its current position
through the cue stroke and physics, including a shot fired in mid-pan. These are visual changes only; shot angles,
world geometry, fixed-point physics, gameplay input and networking are unchanged.
It is a subtle parallax effect rather than a freely rotating table.

To keep rendering time bounded, all nine table backgrounds are generated once
at startup and cached in the existing 128 KiB SPI RAM:

- Output buffers and their metadata: bank 0, 0x0000..0x7fff.
- Practice snapshot reservation: bank 0, 0x8000..0x8fff, untouched.
- Three camera poses: bank 0, 0x9000..0xfbff.
- Six camera poses: bank 1, 0x0000..0xd7ff.

Each pose occupies 9,216 bytes. No transaction crosses a 64 KiB boundary.
Camera changes invalidate the hidden buffer's table region; only fully rendered
frames publish at VSync. Both SPI banks use the interrupted-transaction retry.
Monochrome font/rail rows now use one-bit storage, reclaiming 1,008 program
bytes. All 38 rendered glyphs are checked against the unchanged baseline font.
No external runtime file is required: the cartridge is still one padded .uze
with its embedded dependency payload.

The image uses 60,380 / 61,440 program bytes and 3,263 bytes of static SRAM.
Static data ends at 0x0dbf, leaving 65 bytes before the palette and room for the
64-byte guard. The main stack reservation remains 400 bytes.

The controller-only AVR camera test visits both extremes and returns to center,
checks that aiming never changes ball records, checks precision-aim stability,
and observes the camera stay fixed through an entire shot fired while the view
is still moving. The longest measured
redraw was three video fields. Completed-frame captures form camera-sweep.gif;
no game-state memory writes are used. This is emulator evidence, not physical
hardware qualification.

The current working-tree cartridge is a local camera preview. The published
3dBilliards build 1 and its immutable source archive remain the prior release.
See the camera validation receipts for the exact preview checksum, cross-play
match, title/mouse checks and simulation timing.
