# Full-width scrolling stages

The five fighting stages have editable 214 × 128 PNGs in
`resources/gfx/panorama-*.png`. They retain the current fighter scale (2/3
horizontal, original vertical pixels) and restore both snake pillars from the
320-pixel Amiga scene. The existing custom balcony and seated woman remain in
the centre. Title and menu PNGs remain 160 × 128 and do not scroll.

The camera shows 160 pixels of the 214-pixel world. It follows the fighters'
midpoint through a 16-pixel dead zone, at two pixels per presentation. It stops
following during deaths and endings. Both front and back composition histories
record their camera offset; a changed offset repairs the entire viewport.
Stationary views keep the existing damaged-span renderer and retained images.

Life bars occupy five opaque scanlines at the top of the screen. The left bar
shrinks toward the left, the right bar toward the right, in twelve health steps.
They use existing palette slots and a black backing, with no sprite assets,
transparency or background reads. Health changes invalidate a retained view;
unchanged health does not force drawing. Endings remove the HUD before placing
their original text. Menus do not draw life bars.

This is presentation state only: canonical coordinates, arena limits, collision
boxes, animation clocks and rollback snapshots are unchanged. Fighters, the
head, gnome, projectiles and airborne blood share the same camera transform.
Permanent blood is stamped in world coordinates, including the right-hand
extension. Rewinds restore the entire 214-pixel floor before rebuilding deposits.
Camera movement performs no SD reads: the complete stage is resident in SPI RAM.

The 54 additional background pixels use 3,456 bytes at 124352. The extra pristine
floor rows use 216 bytes at 127808. The eight 256-byte rollback slots now begin
at 129024. Music retains its full 8 KiB ring; effects and sprite data are
unchanged. With the steel-blade masks, total reservation is 130,192 / 131,072 bytes,
leaving 880 bytes. The 640-byte left floor backup moves to 128024.
`data/platform-layout.json` is the generated allocation authority.

`tools/prepare_panoramas.py` is a one-time importer, never a normal build step.
It refuses to overwrite an existing panorama. Edit the panorama PNGs directly;
ordinary builds preserve them. `tests/check_background_inputs.py` verifies those
inputs against the packed data. `tests/check_startup.py --scrolling` checks real
SD loading, camera limits, both framebuffer histories, the independent sprite
pixel oracle, unchanged canonical state and permanent world-space blood.

Scrolling requires a full viewport composition whenever the camera moves;
simulation remains at 50 Hz, while distinct image frequency depends on drawing
cost. Emulator measurements do not replace a physical hardware timing check.

The scrolling/HUD prototype measured 50.0 simulation updates per second with
no raster deadline misses, but about 13.3 new images per second during a pan.
The release-specific timing and cadence reports are stored with the publication
artifacts. Camera pans remain visibly slower than stationary-camera partial
drawing. The bars add three bytes of SRAM and no graphics-bank bytes. Build 15
occupies 61,392 / 61,440 application flash bytes and 3,580 / 4,096 static SRAM
bytes. Only four sprite slots are allocated, matching the compositor's actual
submission limit. The full 8 KiB music ring remains intact.

Release 15 native validation: 113 gameplay fixtures pass with a 150-byte
untouched stack margin. Paired walking/panning retains 50 Hz scheduling with
up to four idle video fields and five-update catch-up bursts. Its pan image
rate is approximately 12.2 Hz; the separate 600-field combat test
measures 49.9 game updates per second with no raster misses.
