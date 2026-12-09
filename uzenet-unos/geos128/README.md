# UNOS GEOS 128 headless core

This is a C128-only runner built from the official VICE source mirror at
`46b1bc4393251f838ce3dadd241c1f567d9371d1`, with a small custom frontend.
It retains the 8502/Z80, MMU, CIA, VIC-II, VDC and drive emulation that GEOS
needs. The executable runs without GTK, SDL, X11, OpenGL, audio output or a
public monitor/input port. This is a specialized VICE build, not a new CPU core.

Build in an isolated Linux checkout:

```sh
python3 build.py --checkout /path/to/vice-checkout --prefix /path/to/runtime --jobs 4
```

Dependencies: C/C++, autotools, flex, bison, xa65, ca65/ld65, zlib and libcap
development headers. If xa65 is unavailable system-wide, unpack its distribution
package under a user-owned directory and add its `usr/bin` to PATH. `build.py`
builds `x128-program` and its libraries, then installs only the stripped C128
executable, native input driver and C128/drive/printer runtime data. Other machine
emulators are not built. `build.json` records the pin, flags and binary digest.

## Capture and input

`UNOS_FRAME` selects one atomically replaced indexed framebuffer file. The
default captures the full native 640x200 VDC desktop at 10 Hz, excluding borders.
The VDC core reports the actual first active raster line; its old fixed border
height does not follow GEOS changing video timing. `UNOS_VIDEO=vicii` supports
diagnostic 40-column capture. `UNOS_FULL_FRAME=1` includes diagnostic borders.

Frame format: `UGV1`, frame:LE32, width:LE16, height:LE16, mouse-x:LE16,
mouse-y:LE16, flags:LE32, 256 RGB colors as LE32, then width*height indexed bytes.
Flags bit 31 selects VDC; bit 30 indicates the native driver has started polling;
low 30 bits acknowledge received input. The file is bounded by validated geometry.

`UNOS_INPUT` is a private mode-0600 Unix datagram socket. A 16-byte command is
`UGI1`, kind:u8, zero:u8, a:LEi16, b:LEi16, c:LEi16, serial:LE32. Kind 1 injects
a native keyboard matrix transition (row, column, pressed). Kind 2 supplies
relative 1351 motion/buttons for diagnostic use. Kind 3 changes the C128 40/80
key. Kind 4 supplies absolute GEOS coordinates and the primary button.
At most one valid command advances per guest tick; malformed input has a bounded
drain budget. No client controls file paths, executable arguments or host commands.

GEOS input must be applied inside its input-driver context, not by asynchronous
host writes into its saved zero page. `input.s` is a new 384-byte GEOS 128 driver
with the standard four entry points. `disk.py` installs it into **a private D81
copy**, retaining the boot configuration's input filename. The driver owns a
small mailbox within its reserved $fd00-$fe7f area. The frontend recognizes its
signature in physical guest RAM; it never guesses which MMU bank is active.
Each pointer/button message waits for the driver's acknowledgement before the
next can replace it, including while disk I/O delays input polling. A heartbeat
distinguishes the real desktop/input loop from the temporary boot background.
The initial remote driver supports the primary button; a second button has no
assigned GEOS action yet. The ordinary emulated C128 keyboard remains active.

## Guest disk

Supply a private operator-owned GEOS 128 D81 image separately. Development used
the original publisher's `G1281581.ZIP` at
https://cbmfiles.com/geos/geos-13.php, SHA-256
`da08e3df6b324fcfe2f808288d836a93906dd3034808c3edd03f617c25aec6b0`.
Its terms permit personal use and prohibit redistributing the GEOS images.
Neither that archive nor its disk contents belong in source/runtime downloads.
The disk template stays read-only; each guest receives its own writable copy.
Guest disks and VM state are temporary, as with the existing SymbOS backend.

## UNOS integration

Build 6 keeps tunnel 9 and `unos-v1`. Kind 7 selects SymbOS and kind 9 selects
GEOS 128; kind 8 polls/acknowledges either stream. Sessions are independently
scoped by account, station MAC and backend. Switching suspends the previous
backend's stream and resumes its VM when selected again. The total graphical
session cap applies across both backends; the default two permits one of each.

The GEOS stream uses the same 248x160 four-color client and RAW/RLE/FILL/COPY
operations. Its native 640x200 desktop is not rescaled. In a GEOS compact poll,
the viewport byte bits 0..5 hold x/8 (0..49), bit 6 selects y=40 instead of 0,
and bit 7 is reserved. Input flags retain x bit 8 at bit 0 and buttons at bits
1..2; bit 3 adds x bit 9. Other flags retain their existing meaning. SymbOS
polls keep the build 5 encoding. Poll length remains 20 bytes.

Hold START+SELECT together to switch desktops. In GEOS, START cycles x through
0/96/192/288/392; SELECT toggles y=0/40. The D-pad and primary click remain local
controls. L/R select a character, X sends it and Y sends Enter. In the browser,
Enter+Tab switches desktops; Enter/Tab pan; arrows move; S clicks; Shift keys
choose a character; W sends it; Q sends Enter. Bootloader 5, ESP8266 firmware,
two UART reads per scanline, 223722 baud, 128 KiB minimum/4 MiB optional SPI RAM
and weighted sampling remain unchanged.

Service options:

```sh
python3 ../server.py --geos128-binary /path/to/runtime/bin/unos-geos128 \
  --geos128-data /path/to/runtime/share/vice --geos128-image /private/GEOS128.D81 \
  --geos128-root /var/lib/uzenet-unos
```

These can accompany the existing `--symbos-*` options. Without a configured
GEOS backend, its HELLO returns service-unavailable; existing clients continue
using SymbOS/terminal as before. Room and browser permissions remain unchanged.

## Validation

`../test_geos128.py` boots the actual guest, checks native 640x200 pixels, uses
the private input path to open File and send a real C128 keyboard transition.
`../test_stream.py` executes the actual C parser, input packer and SPI renderer
at both RAM sizes, including x>511, all horizontal pans, backend isolation and
resume, replay and queued changes. `../../uzenet-browser/test_geos128_web.cjs`
uses the real AVR/WASM, ESP bootstrap, authenticated WebSocket, TLS Room,
sidecar and both guest emulators. It compares every viewport, exercises the
joypad pointer/click and switches back to SymbOS. Physical hardware remains
unvalidated. This milestone supports the GEOS 128 640x200 VDC desktop; alternative
interlaced/high-resolution guest modes require separate geometry support.
