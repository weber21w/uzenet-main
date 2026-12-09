# Custom Lynx with UNOS text output

This server application builds Lynx 2.9.3 with a small native display hook.
Lynx handles HTTP/HTTPS, HTML layout, link selection, forms and navigation.
UNOS renders the result locally with its existing TEXT graphics operation.
The published development build 7 ROM already supports it; no new firmware,
UART settings, framebuffer allocation or client memory profile is required.

The pinned upstream release is:

https://invisible-island.net/archives/lynx/tarballs/lynx2.9.3.tar.bz2

SHA-256: `174b7f2866a60f3247ba75f5c7dbb10b124aede4a1359312de15f3bfebd2050f`.

On Linux, install a C compiler, make, ncurses development headers, OpenSSL
development headers and zlib development headers. Extract that release into a
dedicated directory, then run:

```
python3 build.py --source /path/to/lynx2.9.3 --output /path/to/runtime \
  --archive /path/to/lynx2.9.3.tar.bz2
```

The stripped executable is `runtime/bin/unos-lynx`, about 1.8 MB. It links libc,
ncurses/tinfo, zlib and OpenSSL. `prepare.py` makes two small edits to upstream:
export a composed screen after `LYrefresh`, and also capture before a blocking
character read so form editing is visible. `unos_cells.inc` is included in
LYCurses.c; it reads character/attribute cells from the curses screen. Curses
remains a server-side layout dependency. Its terminal output is discarded.
There is no ANSI escape decoder between Lynx and the UNOS renderer.

## Wire path

```
Lynx HTML layout -> composed character/attribute cells
  -> native UNOS TEXT operations over a private local socket
  -> existing coalescing, sequence and credit stream in Room tunnel 9
  -> Uzebox SPI queue -> local glyph rendering
```

The private socket datagram starts with the 16-byte header
`<4sI4BHH`: `ULX1`, serial32, width=31, height=15, cursor x/y, payload size16,
reserved16=0. The body uses exactly the existing TEXT operation:
`[4,row,column,colors,count,ASCII...]`. Each datagram covers every cell once;
unchanged snapshots are suppressed. The sidecar validates complete coverage,
ASCII, colors and coordinates, keeps the latest snapshot, and transmits only
cells that differ from its predicted client framebuffer. Full local snapshots
allow recovery and coalescing without depending on an earlier private datagram.
They are not sent wholesale over the UART on every update.

Normal text is black on white, links/headings are dark blue, and the selected
link is white on blue. Lowercase uses the same font as the native editor.
Lynx has 31x15 cells inside the 31x20-cell UNOS screen; native toolbars occupy
the remaining rows. The URL field and onscreen keyboard reuse native input.

Enable it alongside the existing server options:

```
--workspace-root /var/lib/uzenet-unos/workspaces \
--lynx-binary /opt/uzenet/unos-lynx/bin/unos-lynx \
--lynx-home https://uzenet.us/try/unos/web.html --max-browsers 2
```

Choose Web in the native workspace. Prev/Next select a link or form control;
Open follows/submits it. PgUp/PgDn scroll, Back returns, Home opens the start
page and Reload refreshes. URL (or START) opens native URL entry; Keys toggles
the clickable ASCII keyboard. SELECT or Workspace returns without losing the
editor buffer. The top-right X closes the browser. Links within the page are
navigated with Prev/Next/Open; direct pointer hit-testing is not implemented.

## Process and network boundaries

Each browser has a private mode-0700 temporary directory and mode-0600 socket.
Its PTY supplies input; all rendered output comes through the native C hook.
Cookies stay in that process and persistent cookie storage is compiled out.
Browser state expires with the native session or when closed. Files and unsaved
editor buffers are not given to Lynx. The default two-browser cap is separate
from the two emulated-desktop slots, within the existing total session limit.

The build disables external-command/exec/CGI features, news and gopher, and
launch restrictions disable host-file URLs, shell escapes, printing, file
management, downloads and option saving. The linked `connect` guard checks
actual destination addresses, including redirected requests, and rejects
loopback, private, link-local, shared-address and other non-public ranges.
Proxy environment variables are removed. `--lynx-allow-loopback` is only for
disposable local fixtures and must never be enabled on the public service.

This browser does not execute JavaScript, render inline images or play video.
Pages that depend on those features will need another browsing backend.
Documents outside the ASCII font are transliterated by Lynx where possible;
remaining unsupported display cells become `?`.

## Validation

Build 9 supports a client-native movable/resizable window via WINDOW_POLL 12.
The server changes the private PTY size, not just the capture rectangle.
The custom output hook validates and emits 18..31 columns and 6..15 rows;
windowed clients use 18..29 columns and 6..12 rows after their chrome.
Legacy clients keep the full-screen 31x15 browser view. The native desktop
graphics stream remains 248x160 and retains all outstanding serials during
resize. A geometry commit invalidates the prediction mask for full repair.
Local borders, outlines and menu compositing stay out of the backing plane.

```
python3 ../test_lynx.py --binary /path/to/runtime/bin/unos-lynx --output /tmp/lynx-proof
python3 ../test_native.py
python3 ../test_stream.py
```

The test loads actual local HTTP documents, follows links, goes back, scrolls,
enters a URL, submits a form, preserves an unsaved editor buffer and checks
browser capacity. It verifies that resulting graphics are TEXT commands and
converge exactly, plus real production-mode loopback rejection, C IPv4/IPv6
address checks and malformed snapshot rejection. The existing C renderer test
covers all printable characters/colors at both 128 KiB and 4 MiB.

`uzenet-browser/unos_fixture.py --lynx-binary ...` and
`UNOS_LYNX_TEST=1 node uzenet-browser/test_native_web.cjs` exercise the real
browser AVR/ESP/Room path. Public HTTPS was also checked with example.com and
uzenet.us. Physical Uzebox hardware has not yet been tested.

Lynx and the included modifications are GPL-2.0-or-later. Preserve its COPYING
and corresponding source when distributing the custom build.
