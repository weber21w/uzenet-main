# Native desktop and Start menu - build 10

## Native Radio

Start > Remote > Radio opens a local UNOS control window for the existing
native C UzeNet Radio server. Choose one of your six persistent Radio Buttons;
station and track text update in the window. Play/Pause/Resume, Stop and Vol-/+
control the same authenticated server session. X, SELECT or Desktop closes the
control window while audio continues behind Files, Lynx, GEOS or SymbOS.
Reopen Radio to pause or stop. Opening the app alone never starts a station.
The current Radio service shares its playback session between devices using
the same account, as with the standalone Radio client.

The server handles station fetching, endpoint fallback, decoding, settings,
presets and adaptive compression. UNOS reuses its v5 tunnel-1 protocol beside
the tunnel-9 GUI stream. Radio commands do not depend on an emulator/guest VM
or on the server drawing its controls. Room checks radio.use independently;
the web UNOS connection also retains its normal Room/SSH permission checks.
If the service/permission is unavailable, the local desktop stays usable.

The native shared codec accepts independently synchronized 1..4-bit packets
and decodes in foreground into an external-RAM PCM ring: 16 KiB at the 128 KiB
minimum and 1 MiB at 4 MiB. A 4096-sample prebuffer absorbs jitter. The existing
262-sample double-buffered PWM mixer consumes PCM, leaving video interrupts
and both UART receive slots unchanged. Local metadata uses bank-zero storage
at 0x6800..0x691f, beyond the hidden framebuffer. No AVR audio framebuffer is
added. Cumulative receive credit bounds in-flight audio and ring writes.

Pause and Stop flush queued PCM. Idle, paused, ended and disconnected output
is centered locally; the client never sends audio/silence upstream and does
not send periodic Radio buffer reports while paused or stopped. The server
stops delivering audio in those states. Normal Room keepalives remain. Actual
silent passages within an actively playing station still use the normal
codec. GUI polls reserve bit 7 of the viewport byte for active audio, reducing
graphics pacing from 20,000 to 10,000 bytes/s while Radio uses the same UART.
The normal graphics rate returns after playback stops.

`uzenet-unos/test_radio.py` executes the actual C control/parser/PCM path at
both RAM sizes, including exact server-codec comparisons, ring wrap, malformed
packets, fragmented TX, GUI multiplexing, starvation, and zero idle traffic.
The browser fixture's deterministic Radio peer uses the real native C encoder;
`test_shell_web.cjs` checks actual AVR playback, background operation and
pause/stop silence through the authenticated browser/Room transport.

## Native Lynx window

Lynx now runs inside a native window. Open Start > Remote > Lynx, or Web in
Files/editor. Drag its title bar to move it; drag the bottom-right grip to
resize it. An outline follows the pointer; releasing commits the geometry
and makes the server browser reflow. The [] title button maximizes/restores.
X or SELECT returns to the native desktop. Closing the window retains its
browser until normal session expiry; it can be reopened through Remote.

Window positions and sizes snap to 8 pixels. The default window is 216x112
pixels with a 25x10 Lynx text view. Sizes range from 160x80 to 248x128 pixels,
subject to the available desktop space; the largest text view is 29x12.
The header and taskbar remain visible. Browser toolbar/footer rows live
inside the window; URL, link selection, Open, paging and Keys still work.
GEOS and SymbOS retain their full-screen viewports.

The client renders the desktop, borders, title controls and resize outline.
Only the window interior is copied from the SPI backing plane. Changed rows
are presented without repainting the desktop, and Start overlays never copy
local chrome into that authoritative remote plane. Geometry changes preserve
outstanding graphics serials and force a full server text repair.

WINDOW_POLL (12) extends the compact stream poll with two bytes, fitting the
existing 24-byte UART request buffer: x | (y<<4), followed by
(width-20) | ((height-10)<<4), in cells. Valid windows stay inside columns
0..30 and rows 2..17, with width 20..31 and height 10..16. The IDLE reply
echoes those bytes. Older STREAM_POLL clients retain full-screen Lynx.
The Lynx PTY is resized to (width-2)x(height-4); SIGWINCH plus redraw wakes
the browser so HTML reflows rather than being cropped.

UNOS now draws its local desktop immediately. ESP/UzeNet negotiation and retries
run in the background; a failed connection updates the taskbar without replacing
the desktop. Connecting the transport does not open a server session or start a
VM. Remote apps start only after an explicit menu selection.

Click Start at bottom left, or press the controller START button. Hover Remote
to open the side menu, then choose GEOS, SymbOS or Lynx. Desktop returns home;
Files/editor opens the existing account workspace. About is available offline.
Selecting an app before the connection is ready leaves it queued while the
desktop stays usable. Selecting Desktop cancels that pending launch.

Browser controls: arrows move the pointer, S clicks, and Enter opens/closes
Start. Use the website's Connect online button to enable the authenticated
browser relay; the ROM negotiates that link in the background. Physical ESP8266
hardware uses its provisioned saved connection automatically. Room and SSH
permissions are still required for server applications.

In a remote desktop, START opens the same local menu. Pan across and Pan down
provide the old viewport controls; SELECT also retains vertical pan for GEOS
and SymbOS. Save sends the native workspace's save command. L/R still choose a
character, X sends it, and Y sends Enter (browser Shift, W and Q). In the native
workspace SELECT toggles files/editor; in windowed Lynx it returns home.
START no longer cycles desktops or sends Save directly.

Files, editing, GEOS, SymbOS and Lynx remain server applications. The local
desktop, Start menus, connection status and About panel need no server. The
original monochrome local VM experiments remain a separate `UOS_REMOTE=0`
profile; this build does not port those VM applications to the four-color ABI.

## Extending Remote

`remote/apps.inc` is the shared menu registry. Each entry gives a client app id,
HELLO request and label. It generates both the popup and the request selector.
Add the matching backend/handshake on the server when adding an application.
The current popup supports six entries before it needs paging.

Native workspace HELLO 10 is unchanged. HELLO 11 selects the same authenticated
native session and opens Lynx directly, preserving the account's edit buffer.
Repeated HELLOs are cached and do not create another browser. Returning through
HELLO 10 restores the workspace while retaining its browser until normal expiry.
Application availability errors return to the local desktop and preserve the
saved transport rather than resetting the ESP.

## Rendering and memory

The shell draws one bounded scanline between UART pumps. While a menu overlays
a remote application, its 9920-byte backing framebuffer lives in bank zero at
`0x4000..0x66bf`, beyond the terminal cell store and below the remote allocator's
reserved 64 KiB boundary. RAW/RLE/FILL/COPY/TEXT all honor this framebuffer base.
The receiver continues applying and acknowledging updates behind the menu.
Closing it restores the latest remote image, including a first picture that
arrived while the menu was open. A held menu click is suppressed until release
so it cannot accidentally click the remote application underneath.

The framebuffer copy/render jobs pause normal stream drawing, but continue
draining UART. Existing SPI queue credits bound incoming graphics during those
short jobs. No AVR-sized framebuffer or menu save-under is allocated in SRAM.
The existing 128 KiB/4 MiB queue profiles, two RX slots, baud and weighted display
hint remain unchanged. Physical hardware validation remains pending.

## Validation

```
make -C default check check-remote UNOS.UZE
cd ../../uzenet-unos
python3 test_shell.py
python3 test_stream.py
python3 test_native.py
```

`test_shell.py` executes the real C shell, link state machine, SPI staging and
renderer at both memory sizes. It checks offline operation, a late connection
without a VM, all menu choices, live save-under, a first frame arriving behind
an open menu, native window drag/resize/maximize/restore/menu/close, returning
home, and unavailable-app recovery. `test_stream.py`
also checks all five opcodes against the hidden framebuffer without touching
the visible one. `uzenet-browser/test_shell_web.cjs` exercises the actual AVR,
ESP bridge, authenticated Room, both real guest VMs, Lynx and native file save.
`uzenet-unos/test_lynx.py` also checks real PTY reflow at all size extremes,
WINDOW_POLL geometry/echo/retries and exact TEXT convergence after resize,
followed by restoration of the legacy full-screen contract.
