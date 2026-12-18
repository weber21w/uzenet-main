# Uzenet Browser

A server-assisted browser for a Uzebox with at least 128 KiB of SPI RAM and a
provisioned Uzenet ESP. Mode 748 displays 384-pixel monochrome text and
192-pixel, eight-color pictures in independently selected eight-scanline rows.
A local 6x8 font gives 64 columns and 28 physical rows: a title, 26 page-content
rows, and a status row. Text and pictures share
one screen without restarting the console.

The server runs Chromium, executes website JavaScript, and converts pages into
readable text, links, simple forms, and picture entries. It sends characters
for local drawing and packed pixels for pictures. Inline previews appear between text paragraphs in eight-row color bands;
64-column text remains above and below, and selecting a picture enlarges it.
Only visible inline previews are prepared, with a bounded per-session cache. Desktop layouts,
canvas applications, downloads, and multimedia are outside this version.
See [server setup and protocol](server/README.md).

Build 4 updates only changed text spans and touches only their affected SPI
bytes. Full aligned text rows avoid the previous readback and per-pixel loop.
New document navigation uses one clear command before drawing content; the
clear already disables the raster temporarily. Routine page views use the full
height without reserving two rows for control explanations. Standalone and
inline SVGs are pictures, and documents without an HTML body no longer crash.

## Build and single-file cartridge

Requires AVR GCC, avr-libc, binutils-avr, Make, a C/C++ compiler, and Python 3.
Kernel and packrom sources are included.

```sh
make
make check
```

The client download is **`default/UZEBROWS.uze` only**. Copy that single file to
the SD card and launch it with the Uzebox bootloader. Packrom pads the program
to 60 KiB and uses `dependency=` to append the startup picture and asset header.
No separate runtime image, font, or data file belongs on the SD card.

Keep the filename `UZEBROWS.UZE` in the SD root to load the bundled startup
picture. A generated diagnostic image is used if that optional picture cannot
be read, including direct emulator loading without an SD filesystem. Online
picture data is downloaded to SPI RAM.

## Server

Requires Python 3.10+, Pillow, Node.js, Playwright, and Chromium. The production
service connects to Room's authenticated local service socket:

```sh
python3 server/server.py --backend chromium
```

An explicit socket path can also be supplied:

```sh
python3 server/server.py --backend chromium --room-socket /run/uzenet/room.sock
```

The application uses protocol version 2 on dedicated Room channel **11**.
Room supplies the authenticated account identity and requires `room.use` plus
`browser.use`. Radio (channel 1), UNOS (channel 9), and the browser can run
together. Browser requests do not use matchmaking, game rooms, or SSH access.
Shared Room, Identity, and API source integration is documented in
`integration/`. Registered accounts receive `browser.use` by default. On API
upgrade, a one-time migration also grants it to existing registered accounts,
excluding guest identities and preserving account status. Later administrator
revocations survive restarts. Founders retain their existing all-permissions
behavior. The browser service unit is `server/uzenet-web.service`. It permits four
independent sessions, keyed by authenticated account and device. The production
unit budgets 768 MiB soft / 896 MiB hard memory and 1024 tasks. A fifth active
session is rejected until capacity becomes available.
No running service or account database is modified by the browser build.

The optional localhost TCP adapter is for development:

```sh
python3 server/server.py --backend chromium --tcp 8769
```

[Try the real ROM in the website emulator](https://uzenet.us/try/browser/).
Sign in with an account that has `room.use` and `browser.use`, then connect.
The page downloads the current official cartridge and runs its AVR code,
including Mode 748 and SPI RAM. Its serial traffic uses the same authenticated
Room channel as the physical ESP path. **Browse as guest** creates an isolated,
short-lived browser identity using the existing guest switch and IP quota.
Guests and registered users share the four-session limit and connection logging;
guests receive browser/Room access only. The browser adds no separate agreement
step after certificate setup.

The default home works offline and includes a sample picture. Use
`--home https://example.com` to start on a website. `--backend auto` reports
when it falls back to static HTML without JavaScript.

## Controls

| Control | Action |
| --- | --- |
| Up / Down | Scroll |
| Left / Right | Select previous / next link or control |
| A / B | Open / back |
| L / R | Previous / next screen of text |
| X | Enter a URL and open character picker |
| Y | Open selected picture |
| START | Reload |
| SELECT | Toggle character picker |

Activate a form field before editing it. In the picker, arrows choose a
printable character, A types, B deletes, START saves a field or opens an entered
URL, and X cancels. Activate the form's submit button after saving its fields.
Closing the picker restores the server's status row.

Joypad, mouse and UzeBus keyboard work together. The UzeMOD-derived reader
reads the standard joypad word, optional extended mouse word, then the port-2
UzeBus keyboard transaction during blanking. It recognizes stock mouse packets
on either port and CC/legacy keyboard adapters. Three physical devices need a
compatible shared interface; two plain controller sockets cannot directly host
three independent plugs. Physical peripheral qualification is pending.

A mouse moves the reversible cursor; left-click opens the action on that text
row and right-click goes back. A keyboard types into the active URL/form field;
Enter saves or opens, Escape cancels/goes back, arrows navigate, Page Up/Down
scroll a screen, and Ctrl+L or F6 opens URL entry. The website emulator exposes
a combined pad/mouse device on P1 and UzeBus keyboard on P2, retaining all pad
bits independently. Click its canvas to focus keyboard input.


## Validation and limits

```sh
make test-rom
python3 tools/emulator_check.py --emulator /path/to/cuzebox --server-preview
python3 tools/emulator_check.py --emulator /path/to/cuzebox --rom default/UZEBROWS.uze --elf default/UZEBROWS.elf --output default/proof-production --boot-only --require-assets
python3 server/test_server.py --integration
python3 server/test_client_integration.py
```

The diagnostic ROM has a debugger command mailbox and does not start ESP
networking. The proof tool executes the actual AVR, compares emitted PORTC
pixels with SPI RAM for both formats, checks sampled scanlines for 1,820
clocks, and saves a native screenshot in `default/proof/`. The normal cartridge
has no debugger mailbox.

The optional server preview replays the real server's built-in page and picture
commands through that mailbox and saves `server-home.png` and
`server-picture.png`. This verifies server-to-AVR rendering separately from
UART transport. The production boot check requires the picture to be read
from the single cartridge's appended payload.

Host tests execute the actual C parser and renderer, verify retries and
malformed packets, and check the package. Server integration tests use local
HTTP fixtures and actual Chromium for JavaScript, links, forms, pictures, and
TCP; another test sends real server output through the actual C client.

The initial profile stays at the provisioned **9600 baud**. Stop-and-wait flow
control limits replies to 80 bytes against a 128-byte receive FIFO. Full
pictures take seconds to transfer. Faster UART profiles need separate timing
validation. Stock UART reception does not report electrical framing errors
or unsolicited FIFO overflow. Physical video, sustained Wi-Fi, and the
production ESP/Room path still need hardware acceptance testing. The local
connection footer reports ESP setup, service capacity, permission failures and
automatic retry timing. START retries a failed connection immediately.

The linker reserves Mode 748's palette/video stack and a separate foreground
stack allowance. SPI bank zero uses `0x0000..0x29ff` for monochrome and
`0x4000..0x7eff` for color. Foreground SPI accesses yield before the raster.

## Source and license

Browser code is GPL-3.0-or-later. Preserve source and license when distributing
the cartridge. See [kernel/font provenance](sdk/PROVENANCE.md) and
[GPL license](sdk/COPYING). `tools/packrom.cpp` is GPL Uzebox packrom 1.7 from
the sibling SDK, including its existing SD/UART/video metadata support. No
sibling source directory is modified or needed to rebuild the client.


Connection metadata is retained in compressed, size-bounded segments for abuse
investigations. The default managed-log cap is 64 MiB; change directory and
max_bytes and retention_days in /etc/uzenet/browser-log.json. The default
age ceiling is 60 days, with daily segment and hourly cleanup boundaries. Oldest segments are recycled as needed.
A durable record precedes each outbound TCP connection, and logging failure
refuses new egress. See server/CONNECTION_LOG.md for fields, export, coverage,
crash behavior and retention limits. This is abuse-response auditing, not a
claim of CALEA certification.
