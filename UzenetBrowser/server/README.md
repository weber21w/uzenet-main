# Mode 748 browser server

The server owns website state and sends 64-column text and packed eight-color
image data to the Uzebox. The normal backend is a persistent Chromium page,
controlled with Playwright. JavaScript runs on the server. HTML is reflowed into
readable text, numbered links, fields, buttons and picture entries. Opening a
picture produces a mixed display: monochrome title and captions surrounding a
192-pixel-wide color region. Image encoding compensates for the approximately
3:2 color-pixel aspect ratio.

Run from the UzenetBrowser directory:

```sh
python3 server/server.py --backend chromium
# Optional override when Room uses another local UNIX socket:
python3 server/server.py --backend chromium --room-socket /run/uzenet/room.sock
# Explicit localhost development mode:
python3 server/server.py --backend chromium --tcp 8769
```

The default transport is Room's UNIX socket at `/run/uzenet/room.sock`. The
browser has its own tunnel **11**, separate from Radio's tunnel 1 and UNOS's
tunnel 9, so the three services can run together. Room authenticates the saved
Uzenet connection and requires the account's `browser.use` permission for both
browser requests and replies. No SSH permission or browser-specific login is
needed. The server scopes each browser session by the authenticated Room user
and station MAC; the MAC is a routing identifier, not authentication.

`--tcp PORT` explicitly enables an unauthenticated development transport bound
only to `127.0.0.1`; it is never opened by the default production command.
That mode uses a fixed development user and must stay local. No service is
installed or deployed by these commands.

## Dedicated service

`uzenet-web.service` is a prepared, uninstalled unit for this layout:

- Project: `/opt/uzenet/UzenetBrowser`.
- Python environment: `/opt/uzenet/UzenetBrowser/server/.venv`.
- Node dependencies: `/opt/uzenet/UzenetBrowser/server/node_modules`.
- Playwright browser cache: `/var/cache/uzenet-web/ms-playwright`.
- Dedicated account: `uzenet-web`, with the group allowed to connect to Room's
  UNIX socket. The unit uses `nogroup`, matching the existing Room installation;
  override `Group=` if the server uses another socket group.

The unit starts only the authenticated Room adapter, preserves browser sessions
across Room reconnects, and runs independently of Radio and UNOS. It uses the
Chromium backend explicitly. Install the pinned dependencies and Chromium in
that layout before enabling the unit; `PLAYWRIGHT_BROWSERS_PATH` must match the
unit's cache path when installing the browser. Optional application arguments
such as `WEB_OPTIONS="--home https://example.com --max-sessions 4"` belong in
`/etc/uzenet/web.env`. Keep production options on the Room transport.

The shared Room changes registering `browser.use` and routing tunnel 11 are
required before hardware requests reach this service. The shared API grants
`browser.use` to new registered accounts and, once on upgrade, to existing
registered accounts. Guest identities are excluded, account status is preserved,
and later administrator revocations remain effective across restarts. The
browser unit and server do not grant permissions or replace the Room service.
The native AVR client uses a provisioned ESP and its saved Uzenet connection.
The dedicated [website preview](https://uzenet.us/try/browser/) runs that same
cartridge in CUzeboxEX WASM with SPI RAM. Its `uzeweb-v1` WebSocket adapter
requires a signed-in account with `room.use` and `browser.use` and forwards
only the browser bootstrap and channel 11 requests. It remains independent of
the UNOS tunnel 9 adapter and game routes. The explicit **Browse as guest** action
uses a separate short-lived identity with browser/Room access only. The existing
guest switch, IP quota, four-session service cap and connection logging apply;
closing the connection revokes its guest permissions and temporary certificate.

The default home is a built-in offline page, including a generated demonstration
picture. `--home https://example.com` selects an initial website.

| Gamepad control | Action |
| --- | --- |
| Left/right | Select previous/next link or control |
| Up/down | Scroll |
| L/R | Previous/next page of text |
| A | Open selected link, picture or form field |
| B | Leave a picture or return to the previous page |
| X | Enter a URL |
| Y | Open/close the selected picture |
| START | Reload |
| SELECT | Toggle the on-screen keyboard |

With the keyboard open, the arrows choose a character, A types it, B deletes,
START saves a form field or opens an entered URL and closes the keyboard;
activate the form's submit button after saving its fields. X cancels. URL entry opens the
keyboard automatically; use SELECT to show it when editing a selected field.
The protocol also exposes a HOME event for clients with an extra control.

Requirements are Python 3.10+, Pillow, Node.js, Playwright and a matching
Chromium installation. The dependency files pin the versions tested here.
For a fresh checkout, create a Python environment and install local dependencies:

```sh
python3 -m venv server/.venv
server/.venv/bin/pip install -r server/requirements.txt
npm --prefix server install
(cd server && npx playwright install chromium)
```

Use `server/.venv/bin/python` for server and integration-test commands when
using that environment. The helper checks `UZE_PLAYWRIGHT_MODULE`, then the normal
Node module search, then the existing repository development dependency at
`build/browser-test-deps/node_modules/playwright`. `--chromium /path/to/browser`
selects an executable. `--backend auto` tries Chromium and falls back to the
static HTML reader. The status row explicitly identifies that fallback as
`Static HTML (JavaScript unavailable)`. `--backend static` selects it directly.
The static reader handles basic links, images and GET/POST URL-encoded forms;
it has no JavaScript or website cookie support.

Each Chromium session has an isolated temporary browser context and no saved
profile. All browser HTTP/HTTPS traffic passes through a local guarded proxy.
It resolves destinations, rejects non-public addresses and connects to that
same checked address, including for HTTPS tunnels and redirects. HTTP fetching
limits responses to 4 MiB; decoded pictures are limited to 16 megapixels. Only
HTTP/HTTPS on ports 80/443 are permitted by default. `--allow-loopback` allows
localhost fixtures and their ephemeral ports; it still rejects other private
addresses. Use that option only for local development. The server does not
expose an anonymous public browsing port.

Rendering remains a simplified reading interface. Canvas-only applications,
complex drag interfaces, nested frames, downloads and multimedia are outside
the current client. Standard text inputs, links and submit buttons are supported;
checkboxes and other specialized controls need further UI work.

## Wire protocol

Constants live in `protocol.py`. Each payload has this eight-byte header:

```
version=2, kind:u8, sequence:LE16, session:LE32
```

One request grants exactly one reply; only one request is outstanding. HELLO
(`0x20`) carries a six-byte station MAC and returns SESSION (`0xa0`), echoing
the MAC with the assigned session. POLL (`0x21`) carries `event:u8,arg:LE16`.
It returns COMMAND (`0xa1`), IDLE (`0xa2`), or ERROR (`0xff` plus one code).
Requests are at most 24 bytes and replies at most 80 bytes. An exact duplicate
of the last request returns its cached reply, so input and graphics commands
are not executed twice. Changed duplicates, skipped sequence numbers and
cross-account/session references are rejected. Sequence wraps at 65536.
Sessions are scoped by Room user and MAC, capped at four by default, and
expire after five idle minutes. The MAC is a routing key; Room supplies identity.

| Command | Arguments |
| --- | --- |
| 1 CLEAR | None; zero display buffers and choose monochrome rows |
| 2 ROW_MODE | row 0..27, mode 5 color or 7 monochrome |
| 3 TEXT | row, column, flags (bit 0 inverse), count, printable ASCII |
| 4 IMAGE | scanline 0..223, packed-byte offset 0..71, count, bytes |
| 5 PALETTE | eight raw Uzebox BBGGGRRR color bytes |

IMAGE uses the Mode 748 three-byte/eight-pixel layout `60006111 62227333
74447555`. The fixed server palette is black, white, red, green, blue, yellow,
cyan, magenta. New image bytes are uploaded before their color rows are selected.
Changes are coalesced against commands already issued to the client; reconnect
HELLO resets that prediction and forces a full repair.

TCP development frames are `[length:u8,payload]`. Room frames are
`[user:BE16,tunnel=11:u8,length:BE16,payload]`; the ESP serial link wraps payloads
as `[0xfb,length:u8,payload]`. There is no separate image file on the console's
SD card. Deployment consists of the single padded `.uze` client bundle.

## Validation

```sh
python3 server/test_server.py
python3 server/test_server.py --integration
python3 server/test_client_integration.py
python3 server/test_room_adapter.py
```

The integration suite starts only temporary localhost HTTP/proxy listeners. It
tests actual HTML link navigation, form submission, image extraction and
Chromium JavaScript execution. The other tests cover packet bounds, account
isolation, retries, sequence wrap, pixel packing and mixed-display convergence.
The client integration compiles the production `firmware/protocol.c` and
`firmware/display.c` into a temporary host library with SPI hardware mocks. It
drives those actual C implementations from real HTTP pages through the Python
service and compares every visible text/image byte and row mode, including
links, form submission, retransmission and malformed-reply rejection.
The Room adapter tests run the production server against a temporary UNIX
socket, exercising partial and combined envelopes, other-channel filtering,
authenticated user isolation, stale requests, reconnect/resume, cached replies
and oversized-record rejection. They do not alter or connect to a live Room.


The default and production capacity is four independent authenticated sessions.
The production unit uses MemoryHigh=768M, MemoryMax=896M and TasksMax=1024;
four sandboxed Chromium sessions were exercised together with private form
state and cross-account token rejection. A fifth session receives busy. An
idle session expires after 300 seconds, freeing a slot.

Protocol version 2 retains existing event numbers and adds KEY=16,
POINTER=17 and CLICK=18. KEY accepts printable ASCII and supported Uzebox
control keys. Pointer/click arguments pack (row << 6) | column, bounded to
28 rows and 64 columns; actionable body rows are 1 through 26. Hit testing uses
the action attached to that text row. Keyboard and pointer events share the
session's ordered input queue with joypad events.


Inline images use eight-row (64-scanline) color previews interleaved with dense
text. Captions and text are prioritized before bitmap upload. Previews are
prepared only for the visible viewport and cached (16 per session), with
row-accurate scrolling and clickable picture bands. Selecting a picture opens
the existing larger view. This is a server update compatible with build 3 ROMs.

The redraw update uses the same protocol: TEXT includes its column and count,
so only the first through last changed cell are sent. Deletions include blank
cells to erase the old tail; inverse/background changes still cover the full
row. Navigation to another document sends CLEAR once, which blanks the raster
while the client clears its canvases. Picture upload and mode-switch ordering
remain unchanged. Two former permanent help rows are page content, giving 26
body rows. URL entry and typing remain responsive during lazy thumbnail work;
backend navigation stays serialized, with accepted input order preserved.

Chromium extraction uses the document element when an HTML body is absent and
recognizes standalone/inline SVG pictures. Action IDs stay stable on unchanged
elements and cannot collide with IDs from an earlier snapshot. Build 4 also
reduces local glyph SPI traffic; server text-span updates remain compatible
with build 3.

The production entry point enables durable outbound connection metadata logging.
See CONNECTION_LOG.md. Defaults are a 64 MiB cap and 60-day age ceiling; oldest
segments recycle first. Configure /etc/uzenet/browser-log.json and restart only
uzenet-web. Requests, redirects and Chromium subresources retain their account
context; query strings and payloads are excluded. The standalone fixture API
(Service without an audit argument) deliberately permits isolated tests without
writing production logs.
