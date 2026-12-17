# Operation Wolf

Use the supplied Master System ROM as the behavior reference. Keep original
single-player rules separate from two-player extensions. Never describe an
input/rendering test or recorded playback as implemented gameplay.

Use Contra's SPI renderer with a 128x72 doubled playfield followed by a
23-scanline ROM-tile HUD (167 active scanlines total; the final black scanline
is skipped). Preserve source
coordinates and simulation ticks independently of presentation. Target a constant 30 pictures per second
until a measured worst-case budget supports 60.

Always distribute a single padded `.uze` containing its concatenated asset/data
payload, using packrom's `dependency=` support. Never require separate runtime
data files on the SD card. Intermediate build files are fine; deployment and
final download instructions must require only the `.uze`.

Keep composition spans large enough to contain complete selected sprite
footprints: the native fast blend path relies on that invariant. Check actual
visible two-field intervals when changing presentation timing; an average FPS
counter alone can hide alternating one/three-field pictures.
