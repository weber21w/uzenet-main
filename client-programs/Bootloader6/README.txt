Uzenet Game Loader, based on Bootloader5
=======================================
Build with make -C default. Target: ATmega644 with official Uzenet USART0
(PD0 RX / PD1 TX). ESP reset on PD3 and GPIO0 on PA7 are released as inputs
without AVR pullups. The selected UART is disabled before entering the game.
UART selection adds no flash bytes or instruction cycles. The optional second
UART build is make -C default MCU=atmega644p UART=1; this preserves the previous
USART1 image and requires separate wiring, without ESP reset on PD3.
The same MCU/UART options apply to fit-status, fit-fast, fit-grant and their
checks. Changing either option rebuilds the objects; atmega644 UART=1 is rejected.
The normal firmware uses 3782 of the 4096 boot bytes, leaving 314 free.
It retains BL5's fixed SD/FAT/SPM entry points, reserved RET vectors and
signature, with version 0x6000 at 0xF006. Existing bootlib remains compatible.
make -C default fit-status builds a separate 3974-byte status-fit.hex prototype.
It combines background update hints and Select-to-update with the X/Y counter
and B/G toggle/save controls. It leaves 122 flash bytes free; see the profile details below.

Experimental fast loading receiver
----------------------------------
make -C default fit-fast builds default/fast-fit.hex at the real F000 boot
address. It includes page status and all browser controls and uses:
.text 3920 + .tile 24 + .prog 112 = 4056 bytes, with 40 flash bytes free. The layout
gate checks the fixed bootlib table, signature/version and FF90/FFAA entries
before producing HEX. This is a hardware-test prototype, not a deployed build.
The older measure-fast target still produces a relocated ED00 ELF for models
only; do not flash that ELF. SD deployment still uses only the self-contained
padded theme-editor/build/UZENET.UZE; no separate font or data file is needed.
All profiles share the smaller ring consumer. The status profiles also use
the compact whole-query sender. Boot transfers now reuse BL5's SD CRC16
helper, saving 30 flash bytes. Use the matching PC sender and Room server;
older CRC32 transfer endpoints are incompatible. The .uze header CRC32 and
page-status ROM identities are unchanged. Normal/status/fast retain AVR
plus/zero quoting; the matched grant profile moves it into the ESP.
The two-byte CRC send/check paths and shared reply initialization save another
10 bytes in every profile; removing a redundant update-tag mask saves two more
in the status and fast profiles. Sharing the single-file autoflash entry and
caching marker pointers saves another six bytes in those profiles (four in
normal). Exact-cycle delay sharing saves a further sixteen in fast-fit.
Another four bytes come from reusing zero-valued registers after theme lookup
and SD reads. Sharing the remaining text porch delay saves four more in fast,
and five-step UART polling in the loading delay saves two. Its cycle count
is unchanged, with polling every 50 cycles instead of 80 inside that loop.
Eight more bytes in every profile come from UART service-entry fall-through,
a bottom-tested browser row loop and smaller fallback/font-seek loops.
Fast-fit saves six more bytes by keeping its video line counter in GPIOR2
and saving SREG on the interrupt stack. This uses one additional stack byte;
compensated waits retain all sync/DAC edges and the 154-cycle HSYNC call.
Placing the SD packet writer beside its common returns saves six bytes in
every profile; sharing the directory scanner's empty-result flag saves two.
The shared programming path saves another ten bytes by using the fixed SD
workspace already prepared by browser, UART and game-request entry paths.
Reusing the received status-packet pointer and sharing tag masking saves six
more bytes in the two update-enabled profiles.
Using SBI to clear the timer flag after browser rendering and VSYNC saves
eight more bytes in every profile. Both return one cycle earlier after the
last visible edge; sync edges and UART polling times are unchanged.
Sharing the SPI RAM read-from-zero entry saves four more bytes in fast-fit
and two in each other profile, without changing setup cycles or stack depth.
Sharing the normal-line counter decrement inside the fast HSYNC helper saves
six more bytes. Sync/DAC edges, UART polling, complete call durations and
stack depth are unchanged. Update profiles save another two bytes by using
the aligned cache pointer to count each four-byte CRC. All profiles save two
more by rewinding the SD reader's existing pointer when inspecting a UZE header.
Reusing that pointer for theme copying and retaining the directory slot offset
across its sector-boundary check saves another six bytes in every profile.
Sharing the empty-payload dispatch for progress/X and reusing that nonempty
check for F saves eight more bytes. A word subtraction when validating the
SD executable size saves two more. Valid commands, CRC gates and the 60 KiB
flash limit are unchanged; rejected commands still cannot write SD or flash.
No features or protocol fields were removed.

FAST_RX replaces tile rendering during loading with one centered white/red
scanline and 128 progress steps. Other loading lines return to foreground.
A fixed 34-cycle UART helper runs in HSYNC, VSYNC waits, the bar and foreground.
Payload bytes go straight to an already-open sequential SPI RAM write at
fCPU/2. The existing ring still handles control bytes and any payload bytes
queued while parsing the frame header; those drain in order before direct
streaming starts. SPI ownership ends exactly at the advertised payload length.
CRC16 is checked in a RAM readback pass before any SD writes or flash erases.
Both staging and readback use fCPU/2; the SD clock is restored before dispatch.
Readback now overlaps the next SPI byte with BL5 CRC16 calculation. The final
iteration clocks one unused RAM byte; it neither changes the checksum scope nor
writes outside staging. The timed model checks completion before every read.
The original 39 network progress positions remain wire-compatible and scale
to the new 128-step display; local flash progress uses the full resolution.

make -C default check-fast runs instruction/cycle and protocol models. The
cycle model checks every bar position, original sync edge timings, UART errors,
ring wrapping, the timer guard and continuous payloads through vertical sync.
60 KiB streams pass through 80 and 78 CPU cycles per byte (3.58 Mbaud nominal
and slightly faster), with no payload ring use or byte/SPI collisions. These
are modeled receive capacities, not hardware/ESP throughput measurements.
UART initialization remains 9600: coordinated PC/ESP baud switching and real
hardware validation are still required. CRC/SD/SPM time is additional.
The browser icon, author/description, themes, X/Y and B/G controls remain.
FAST_RX reads the controller in foreground with interrupts enabled; sync can
stretch its latch/clock pulses without changing their sequence. Its small
error panel shows E1 (SD/theme unavailable), E2 (missing SPI RAM), E3 (empty
ROM list), or E (transfer/program failure). E1/E2 use built-in glyphs.
See default/fast-validation.json for the real-address ELF's timing results.

The 3.58 Mbaud receiver is now integrated in fast-fit. Additional polls fill
existing HSYNC/VSYNC/bar delays, preserving sync and DAC edges. Reply completion
waits for hardware TXC instead of two video frames; clearing TXC and writing
UDR are atomic so an intervening VSYNC cannot produce a stale completion flag.
The normal/status builds retain their original sizes and transmit paths.

At high baud, the ESP or direct PC sender must pace control bytes locally:
at least 80 us of idle time after each header/CRC byte, except for a 1 ms guard
after the opcode, and at least 80 us after the payload before its CRC. Payload
bytes themselves run continuously. This gives the foreground parser time to
finish a possible VSYNC and arm SPI, and lets HSYNC receive CRC/progress during
readback. No server round trip or new wire field is added. TCP write boundaries
or server-side sleeps cannot enforce these UART gaps after buffering.

tools/check_fast_frames.py exercises the linked parser, SPI RAM write/readback,
CRC, UART FIFO and transmitter together. Full 60 KiB and 126-sector-window
cases pass, including queued progress, reply-to-next-command handoff, short
commands across timer phases and quoted CRC replies. Unpaced high-speed
commands intentionally fail the regression. Reports: default/fast-validation.json
and default/fast-frames-validation.json. These models stop before SD/SPM;
the functional upload suite separately checks CRC-gated writes and programming.

custom-firmware/src/un_boot_pace.c in the Uzenet repository implements the
local pacing state machine and passes fragmented/coalesced-input tests. It is
not yet connected to the ESP-AT bridge; its adapter must provide bounded writes
and a drain through the final physical stop bit. The coordinated baud switch,
return to 9600, reset/error recovery and physical qualification remain open.
The earlier isolated proposal remains in default/baud-358-probe for history.

The experimental matched transport is now built with make -C default fit-grant.
It occupies 4084/4096 bytes (.text 3948 + .tile 24 + .prog 112), leaving 12
bytes free. BSS stays 3148. All browser/update controls, CRC checks, version
6000 and fixed BL5 entry points remain. fast-fit keeps the earlier paced
transport; grant-fit requires the corresponding custom ESP or PC sender.

The 2026-11-07 pass saves another eight bytes in grant-fit: four from shared
SD setup and FAT initialization fall-through, two from the status parser and
two from the grant sender. No feature or wire change. Measurements, source
snapshots and check logs are in default/optimization-20261107-fallthrough/.

A second pass shares required-byte receive failures across the frame parser,
browser Update action and baud handshake, saving ten more grant bytes. The
helper discards its own return address before entering the existing error path;
raw draining and the test-only catalog retain their carry-return behavior.
See default/optimization-20261107-receive/ for measurements and checks.

The matched AVR now sends local 0x1E to enter boot mode/discover, or 0x1F
followed by five raw bytes to enter/query a browser row. The ESP answers
UNFS discovery locally and supplies cached update hints from 32 executable
CRCs shared across pages. Local UNFS confirms ESP service presence, not server
connectivity. Background L/? requests refresh hints after five seconds while
the AVR keeps browsing; positive hints expire after fifteen seconds. Unknown
or offline entries give no positive hint. CRC/row matching prevents late replies
from marking a different game. Tunnel transitions and release invalidate hints.
Explicit Update & Play always bypasses the cache and is never replayed after
reconnect. The ESP adds server +/zero escaping; partial local queries expire
after 100 ms. This local service adds no AVR flash bytes or wire fields.
Selecting Update while offline returns to the browser through a local ESP
exchange using the existing CRC-checked X command and both baud handoffs.
No SD/flash write is requested. A connection arriving during it cannot replay
the action; the greeting and completion stay local. No AVR timeout is needed
on the successful return path, and no successful update is claimed.
All AVR transfer replies are raw too. Every game-launch path sends local 0x1D
and drains it before releasing the UART. This removes eight AVR bytes of
escaping and adds six for safe release: two saved overall. Direct PC --grants
uses the same local format; the ordinary paced profiles are unchanged.
Online browser release now fences delayed server replies with Room's existing
ping/pong. The ESP holds up to 512 early game bytes in its idle frame ring until
old status traffic is drained. The AVR still starts the game immediately, with
no added flash cost. Pair with updated Room: a ping before the boot greeting
cancels a crossed takeover without SD/flash writes and resumes ready beacons.
Timeout, buffer overflow or a connection change discards held input and fails
closed; no buffered game traffic is replayed into a replacement connection.
The local command bytes are reserved outside framed game traffic; UNFS.txt
specifies their scope, raw-body handling and unchanged server representation.

Other ESP firmware: graceful service discovery is deferred (2026-11-06).
The current AVR sends background queries before recognizing a service and
accepts a bare ESC outside counted status replies as transfer entry. Silence
normally leaves SD browsing usable; Update without a supported responder can
time out. The custom ESP's local offline return does not cover other firmware.
A versionless recognition prototype waits for UNFS before enabling status
queries, the Update action or ESC entry. Measured against the preceding
4064-byte build, it adds 60 bytes: 4124 total, 28 over the 4 KiB budget, with
unchanged BSS. This is one measured implementation,
not a minimum-size claim. Keep this low-priority safeguard deferred rather
than cut browser features or change the fixed bootlib layout. Size-only source
and report: default/discovery-probe/measure.py and measurement.json. Its ELF
is relocated into application space, is not a usable bootloader, and has no
HEX output. The grant build now uses 4078 bytes / 18 free; discovery remains
deferred at the user's request.

The Room server emits UNFS followed by ESC for each service entry. At 9600,
the optional ESP bridge recognizes this reserved raw-mode prefix outside
PA7 gameplay. The AVR drains its original greeting, switches to the fixed fast
baud and waits for the ESP's raw 0x11 ready byte. Header, payload and CRC each
require a local 0x11 grant; these bytes never reach the TCP server. The ESP
holds later bytes in a bounded queue and applies TCP backpressure. No fixed
per-frame delays or additional network round trips are used.

F/P/X finish by draining the completion reply, restoring 9600 and waiting for
the ESP's ready byte before game/browser handoff. The ESP holds the last server
completion bytes until it has queued that return-ready byte. Both transitions
use a single 3 ms local ESP guard. Timeout, malformed traffic or UART overflow
restores 9600 and quarantines old network data until the transparent connection
ends. Reconnect or reset is currently required after a failed transfer; there
is no automatic replay/reconnect policy in this adapter.

The standard custom-firmware ESP8266 development package now enables
CONFIG_UN_BOOT_STREAM in build/dist/uzebox-pa7/esp-at-un.bin. Explicit
--boot-grants still produces a separate build/dist/boot-grants package;
--no-boot-grants builds without it. The 1 MiB profile keeps it disabled by
default. Saved UART settings are unchanged. tools/send_uze.py --grants provides the same transport
for a directly connected PC UART; its existing appended-data restrictions stay.
SD installation and Update & Play still use the server's complete-file path.

make -C default check-grant checks linked AVR timing, both baud handoffs,
bootlib layout, video, page status, fonts/navigation and the PC sender. ESP
host tests exercise the actual bridge, including bounded concurrent writes,
quoted read replies larger than the upstream ring and game bytes arriving
during the return handshake. Room's real local TLS tests cover SD installation
and Update & Play. Physical UART sampling, sustained Wi-Fi throughput and reset
behavior remain unqualified. Reports: default/grant-validation.json and
default/grant-handoff-validation.json. The old isolated 4022-byte probe remains
in default/boot-grant-probe for history; it excludes these baud handoffs.

SD loading
----------
Copy theme-editor/build/UZENET.UZE to the SD root. It contains both the theme
editor and the font/colors BL6 reads. Keep that exact filename. Build it and
the matching firmware with make -C default. FAT16/FAT32, fragmented files, SD/SDHC,
and either an unpartitioned card or its first partition are supported.
Hold a controller button during reset to enter the loader. Up/down selects
an SD game; Left/Right selects the first ROM on the previous/next 16-entry
page, wrapping at either end. Held direction buttons move once per press.
Start flashes the displayed selection. In status-fit and fast-fit, Select
requests Update & Play; the normal build keeps Select as another local-play
button. Actions take priority over simultaneous direction presses; Start
wins if Start and Select are pressed together. Exactly one game .uze file flashes
automatically after the startup window unless a controller button is pressed.
UZENET.UZE is excluded from that automatic count but remains selectable in
the ROM list. An editor-only card opens the list instead of auto-flashing it.
Ordinary SD loading needs no SPI RAM.
SD flashes start immediately after header validation; the old request delay
and the remaining one-frame pause are removed.

Sixteen titles are visible at once, with a solid eight-scanline selection bar, page switching,
wraparound and an X/Y counter. Selection and count are 16-bit: up to
65,535 ROMs in the root directory, subject to the filesystem's directory
capacity (FAT16 roots commonly have only 512 slots, shared with other files).
Only the visible page's sixteen 32-bit start clusters are cached: 64 bytes
instead of 1020. Crossing pages rescans the directory; moving within a page
reuses the titles and cluster cache, reading only the selected header. Large
directories therefore take longer to enter and change pages. Counts stop
at 65,535 rather than wrapping, and the counter accommodates five digits.
See default/emulator-paging/romlist-300.png for a native 300-ROM capture.
The selected game's 16x16 RGB332 icon is
at the lower left. Author and description appear to its right, starting on
the same row. See default/emulator-romlist/romlist.png for a native capture.
A single full-width white scanline is the progress track (row 23, columns
0..37: 228 pixels). Red advances left to right in six-pixel steps after
verified SD/direct-flash sectors. Browser selections, game requests and
UART/network operations share a black loading screen with only this line.
Loading clears the list, icon, metadata and theme backgrounds. It needs no
SD font or theme. The browser still shows all its normal icons and details.
Direct UART/TCP loads carry only sector-padded executable data. The host
validates the .uze header, target, size, executable CRC and absence of appended
dependencies before sending; the AVR validates frame CRC and length before
programming. FAT traversal, SD and UART programming reuse res_sd_sector.
The spare sector buffer holds the page-status prototype's visible CRCs and
cached row pointers, using existing space in its sixteen-byte records.
Network SD installation advances the line after successful write windows,
using server-computed positions (0..38). Flashing starts a fresh bar after
installation. The shared bar-only screen saves 12 firmware bytes; richer
loading screens remain deferred.
The track is also visible while idle; direct-F reception keeps it empty
until the complete executable has passed CRC and programming begins.
See default/emulator-progress/progress.png for a native SD-flash capture,
and default/emulator-request-icon/request-progress.png for a real game
calling Bootld_Request with no theme file. Run its capture.py to reproduce.
An experimental game-supplied textured bar is available in bar-demo/.
BARDEMO.UZE previews a reserved SPI RAM mailbox at 0x1FF00, 1..8-pixel
heights, row positioning and repeating filled/empty 6x8 patterns. That separate
candidate remains experimental and is not enabled in the production profiles. See bar-demo/README.txt.

B (bootloader first) / G (game first) shows the boot preference. The B button
toggles it; Start/Select
saves it when choosing play or update. Only raw EEPROM byte 0x16 is written, and only if
changed. Zero means loader first; nonzero, including erased 0xFF, means game
first. Games initialize the rest of EEPROM. A startup button always permits
returning to the selector.

SNES mouse scrolling is not implemented yet. The controller reader currently
samples 16 bits; mouse movement needs a 32-bit read plus threshold handling.

Complete-file SD installation over the ESP tunnel
-------------------------------------------------
The Uzenet Room server can create or replace a file in the SD root using its
original 8.3 name. A .uze is saved in full: header, padded executable and all
appended assets. Files larger than SPI RAM use multiple staged write windows.
The server owns FAT allocation and directory updates; the AVR checks each
window's CRC before writing any sector. After the complete plan succeeds,
the server can request SD-to-flash programming or return to the selector.

Queue a job on the server with uzenet-queue-boot (or invoke the checkout's
uzenet-room/queue_boot.py). Supply the numeric user ID and the authenticated
device's public-key SHA256 from Identity, not the whole certificate hash:
  uzenet-queue-boot GAME.UZE --user ID --certificate-sha256 HASH --install
  uzenet-queue-boot GAME.UZE --user ID --certificate-sha256 HASH --sd-only
  uzenet-queue-boot UZENET.UZE --user ID --certificate-sha256 HASH --sd-only
Without either option, standalone ROMs flash directly; ROMs carrying appended
assets automatically use SD installation followed by flashing. SD-only mode
also accepts other nonempty 8.3 files. It does not trigger single-file autoflash
when returning to the menu. The card must already have a usable FAT volume;
this is not a card formatter, recursive directory copier or remote ROM browser.

The ESP must already provide its certificate-authenticated transparent tunnel
at 9600 baud. Firmware sends L periodically indefinitely. Room replies UNFS;
when a device-bound job is queued, it follows with the single ESC byte (1B).
The same CRC-framed service supports UART and TCP. There is no AVR-side TLS,
AT parsing or version negotiation. Install current firmware and matching server
code together: service entry is now ESC, and F contains only the sector-padded
executable. Earlier UZENET entry/header-bearing F senders are incompatible.

At 9600 baud, the server defaults to 800 bytes/sec. Room now accepts a higher
UZENET_BOOT_BYTES_PER_SECOND setting (1000000 for a fast path with backpressure)
and exempts exclusive boot transfers from its normal 40000-byte/sec throttle.
The 1 MB/sec ceiling is independent of UART baud: the current 3579545-baud
target carries about 358 KB/sec of continuous 8N1 payload. The AVR need not
request a server rate. Local control pacing and CRC/SD/SPM time are additional.
The ESP must stop consuming TCP when its bounded UART queue fills; TCP then
slows the sender. The pinned UART driver blocks for space, but the complete
TLS bridge still needs hardware validation. Fast writes now batch up to 4 KiB
to avoid tiny sleep/TLS overhead; the default keeps 32-byte chunks.
This changes server pacing only; the coordinated AVR/ESP baud switch remains
pending. No AVR code or wire fields were added for this server option. SD windows
contain up to 126 sectors (65394 staged bytes), with one acknowledgment per
window and no per-sector delivery round trips. A five-byte progress frame
follows each W, with a second completion but no extra round trip. Metadata discovery uses sector
reads. Speed and estimated time remaining are saved in active/progress.json;
they update at window boundaries and are not displayed by the AVR.

Jobs are claimed durably and never replay automatically after disconnect.
Inspect active/result, progress.json, plan.json, snapshot.bin, windows/ and
helper.log before an explicit --replace. A failed write may have changed part
of the card. Replacement allocates a new copy before publishing it, requiring
room for both copies; this is not a power-loss journal. An installed-program-
accepted result means the SD file is installed and flashing was accepted;
the existing SD programming path does not report final success to the server.
See the sibling uzenet-master/uzenet-room/README.md and UNFS.txt for details.

Bootloader-owned update checks and Update & Play
---------------------------------------------------
The game-side fixed-address network takeover has been removed. Bootld_Request
at F030 retains its original BL5 SD-file semantics; bit 7 no longer enters the
network selector. The game-side UzenetBootloaderCanInstall/Install adapter was
removed too. Existing legacy Room check/queue messages do not provide a
bootloader handoff and do not trigger automatic installation.

default/status-fit.hex is linked at F000 and passes the same fixed bootlib
layout check as the normal image. It occupies 3970 bytes, leaving 126 free, including
the fixed font and flash programming sections. It includes X/Y, the B/G
indicator, B-button toggle and save-on-flash controls, using raw EEPROM byte
0x16. Icons, author/description, 16-entry pages,
16-bit selection/count, themes, automatic single-file flashing and all
SD/UART/TCP transfer paths remain. Selection highlight costs ten bytes;
inverting foreground/background would not reduce that code.

A server-formatted suffix such as +~25m marks a known older release and its
approximate install time to the right of the complete 32-character title. Each background query carries its visible row (0..15) and the existing
executable CRC. A reply must match that row's current CRC. Late replies for a
different ROM are rejected; the same CRC on another page is still meaningful.
The suffix lives in VRAM, and moving within a page preserves it. No protocol
version or new .uze metadata is required. Unknown ROMs and lookup failures
remain unmarked; absence of '+' does not prove a ROM is up to date.

Room's read-only release-history lookup owns build comparison. The AVR sends
one complete six-byte query per foreground poll and does not wait for replies.
The shared sender waits for local UART readiness, with video/RX interrupts
continuing. Plus quoting can expand a query to ten wire bytes (roughly 6-10 ms
of airtime at 9600; interrupt work can extend foreground completion). Page
changes and service entry happen between complete queries, so there is no
separate query snapshot, partial-TX state or transfer-entry drain routine.
Retained official release files are needed to recognize older CRCs.

Start plays the installed SD version; Select requests Update & Play using the
selected row's cached CRC. The browser switches to the existing loading bar
and stops accepting navigation until the operation returns. The server enters
the transfer service immediately, resolves an unambiguous older official
release, and installs the complete latest .uze before requesting SD flashing.
It finds the SD copy by CRC and preserves its original 8.3 filename, including
when the published filename differs. Missing or duplicate SD matches reject
the update before any writes. Files larger than SPI RAM are supported.

No-update/unknown/ambiguous releases, busy jobs and missing SD return to the
browser without writing the card. No SPI RAM shows E2; server silence or
transfer failure uses the existing error path. There is no extra choice
dialog, button legend or cancel control during a transfer. The '+' badge is
a hint; Select always asks the server to resolve the selection afresh.
Read-only hints are cached on the server for up to five seconds to reduce
repeated helper work. Updates bypass that cache.

Browser requests become active jobs immediately; they never remain pending
for a later L. Interrupted/uncertain jobs require explicit server-side review
before retry. Explicit server-queued installations remain supported. Nothing
installs automatically merely because a '+' appears. Normal Bootloader5.hex
keeps the counter/boot controls and excludes status and this update action.

make -C default check-status builds and checks the fitting candidate. Tests
cover partial/late replies, page races, 16-bit browser indices, CRC changes,
quoting, UART errors, local-TX waits and transfer handoff. measure-status
retains an ED00 instruction-only ELF for experiments; never flash that ELF.

Direct PC flash
---------------
Connect a voltage-compatible UART adapter to PD2/RX1, PD3/TX1 and GND.
Install pyserial, enter the loader, then run:
  python3 tools/send_uze.py GAME.UZE --port /dev/ttyUSB0
Or wait indefinitely for the loader's L request:
  python3 tools/send_uze.py GAME.UZE --port /dev/ttyUSB0 --serve
Validate without hardware:
  python3 tools/send_uze.py GAME.UZE --check
This small PC tool flashes standalone executables; use the server installer
for SD files/appended assets. All service actions require >=128 KiB SPI RAM.
Direct flash still works without an SD card/font, using the fallback display.
Flash is CRC-gated, then verified before the completion response and game boot.

Font, theme and errors
----------------------
UZENET.UZE is exactly 62970 bytes: a 512-byte standard UZE header, a program
area padded to 61440 bytes, and a 1024-byte mutable theme at offset 0xF200.
The header's executable size/CRC excludes that theme, so editing it leaves
the program intact. The loader follows the FAT chain to logical sector 121
and reads two sectors; it does not read the padded executable to reach them.
Resource offsets below are relative to 0xF200:
  0..759:   95 eight-row glyphs, printable ASCII 32..126;
  760..775: 16 foreground RGB332 colors;
  776..791: 16 background RGB332 colors;
  792..983: one palette-selection byte per active scanline;
  984..1023: reserved.
A scanline byte's high nibble selects foreground, low nibble background.
The default preserves BL5's palette, adapted to the list and details panels.
The selected ROM row uses foreground and background palette entry 1 across
its full width. Those two SD colors control the solid bar and its text;
other scanlines retain their theme colors. No arrow glyph or extra RAM is used.
Select BL6 Theme Editor to choose a font, colors and scanline ranges with a live
228x192 preview using the same renderer. Start toggles the full preview;
Select cycles colors/scanlines/fonts; X saves, B undoes, and Y opens actions.
Fonts are Classic BL5, Terminal and Bold, all with uppercase and lowercase.
Existing custom fonts are preserved until another is chosen. Font selection
adds no bootloader bytes: the editor saves the chosen 760 raw glyph bytes.
The editor writes and verifies its existing theme sectors through bootlib,
preserving the executable and reserved padding. See
theme-editor/README.txt for controls and error codes. Rendering uses internal
RAM: 760 glyph bytes and 224 theme bytes, with no SPI RAM dependency.
The loader reserves foreground/background palette entry 15 for red/white and
overrides scanline 191 to select them. Keep that entry free in custom themes.
A generated eight-byte progress tile occupies existing RAM alignment padding;
the resource block retains its full printable ASCII font. assets/UZENET.FNT
is now only a build input generated from assets/font-columns.txt; BL6 loads
the appended theme from UZENET.UZE on SD.

Built-in error codes work without the SD font:
  E: transfer or flash programming failed;
  E1: SD unavailable, or UZENET.UZE missing, wrong-size or unreadable;
  E2: a service action requires >=128 KiB SPI RAM, not detected.
Only E, 1 and 2 are embedded. A network SD installation can supply a missing
font; normal SD selection waits for it. Icons are disabled while their buffer
is reused for installation/programming.

Validation and remaining work
-----------------------------
make -C default runs linked-instruction checks for layout/bootlib, request handoff, navigation, HSYNC UART,
video/theme/icon, upload and SD endpoint, SPI RAM, fonts, SD reads/writes/FAT,
and wire checksums. make -C default check-unfs-fat exercises disposable FAT
disk images (dosfstools required). The sibling server's test-boot-stream,
test-boot-tunnel and test-boot-exclusive targets exercise real local TLS,
certificate authorization, installation/replacement, errors and no replay.
Native CUzeBox tests cover the progress line, 20- and 300-ROM lists and nine
autoflash/EEPROM/fallback scenarios. The 300-ROM check crosses index 255/256
in both directions, tests Left/Right and held page buttons, wraps first/last,
verifies partial pages and flashes a
unique executable selected above index 255. Linked directory checks cover
counts through 65,535 and saturation with 65,536 matches. Static SRAM usage
is 3138 bytes normally, or 3148 for status-fit and fast-fit. Physical ESP/UART, SPI RAM, SD writing and TV output still need
hardware validation. These source changes have not been deployed.
Interrupted installations require a complete redownload. Server resume/repair
support was removed by project choice; existing diagnostic records, publication
ordering and no-automatic-replay behavior remain. See UNFS.txt for checksum
coverage and the proposed optional dependency CRC (not yet implemented).
Browser update hints now show server-formatted ETA labels such as +~25m at
columns 33..37; titles move to columns 1..32 without truncation. Five blank
font tiles clear a hint. Select starts the update directly, without a prompt.
This replaces the confirmation proposal and adds six flash bytes plus five
SRAM bytes. Grant now fits at 4078 bytes with 18 free. The server estimates
installation of the entire replacement UZE, including concatenated assets.
See UNFS.txt and default/browser-eta-20261107/ for protocol, checks and builds.
The old default/preview-probe and default/eta-probe reports are historical
experiments; the production ETA is now integrated with ESP and Room.
Subminute estimates now show seconds, e.g. +~ 3s for a padded 60 KiB game.
The browser fixture includes the complete 45.1 MB SFA2 package (+~16m).
These use 50000 B/s effective installation and a 1000000 B/s server ceiling;
hardware throughput remains unmeasured. See default/browser-eta-sizes-20261107/.
ETA correction: the original five-second allowance was a placeholder, not an
actual loader delay. It is now one second for final programming, provisionally
using the reported BL5 SD-flash time. The earlier CMD24 grant AVR model for a padded
61952-byte UZE gave 0.544 s receive/CRC + 0.390 s SPI-RAM copy/SD writes,
with an instantly ready card. Adding a one-second flash suggests a roughly
two-second fast case, before FAT/network/setup work and card stalls. The
357955 B/s raw UART rate is not the complete installation rate: that model's
file throughput is 66374 B/s before stalls. The provisional 50000 B/s ETA
therefore remains conservative at +~ 3s. See default/eta-timing-20261107/ for
the earlier CMD24 timing model and ETA correction; hardware testing is pending.
The CMD25 pass reduced that modeled total from 0.933 to 0.817 s
(about 12.4%, before flash programming and card/network delays). It uses server-supplied consecutive-run flags within each
519-byte record. Fragmented files still share large network windows. Each run
starts with CMD25 and ends with FD; data errors use CMD12 abort. The ESP grant
gate remains paused throughout SD writing, including final busy waits. RAM
sector fetches now use fCPU/2, switching to fCPU/8 before SD is selected.
That pass added 52 AVR bytes: grant then fit at 4094/4096, with 2 bytes free.
All fixed bootlib vectors, the signature/version and the flash API remain.
The W record layout changed: matching AVR/Room/PC sender builds are required;
the ESP image needs no change. See default/multiblock-20261107/ for validation.
The following pipeline pass saves eight bytes in status/fast/grant (four in
normal) by sharing the SD buffer pointer, shortening the CMD58 error branch
and checking a reply row against the visible count before masking it. Fast
and grant spend six of those bytes overlapping RAM reads with CRC calculation.
That pass left grant at 4092 bytes, with four free; BSS and features unchanged.
The same 121-sector transfer now models 0.468 s receive/CRC + 0.272 s SD writes
= 0.740 s, about 9.4% less than the CMD25 baseline. This excludes flash, card
busy time and network/setup delays. The server ETA assumption stays unchanged.
Snapshots, full checks and timing: default/optimization-20261107-pipeline/.
A further six bytes are saved in every profile: the startup I/O loop checks
its end pointer instead of a sentinel, and the flash caller uses the existing
Prog_Sector result flags. All 38 startup register writes retain their order
and values, including adjacent watchdog/clock/vector-select writes. The fixed
112-byte programming section is byte-for-byte unchanged. That pass left grant with ten
bytes free; features, wire formats, SRAM and the CRC/read pipeline were retained.
The theme editor's derived startup uses the same end-pointer loop; its rebuilt
UZENET.UZE retains the appended theme and passes native edit/save/reset checks.
See default/optimization-20261107-startup/ for snapshots and validation.
Control-flow placement saves another six bytes in grant (four in status/fast,
two in normal): the missing-RAM error falls through to its NAK/wait tail,
the grant baud check uses a short failure branch, and selected SD games fall
through to the programmer. Start still wins over Select when both are pressed.
That pass left grant at 4080 bytes with sixteen free; no features or wire formats changed.
See default/optimization-20261107-flow/ for snapshots and validation.
SD initialization saves another two bytes in every profile by retaining the
zero in r25 while r24 configures SPCR, then using r25 to clear SPSR. Grant is
4078 bytes with eighteen free. SD initialization commands, retry/error paths,
SRAM layout and the fixed programming section remain unchanged.
See default/optimization-20261107-sdinit/ for snapshots and validation.
The native autoflash check accepts BL6_FIRMWARE (an ELF/HEX basename) and
BL6_EMULATOR. Builds explicitly selecting UART=1 require the isolated USART1
emulator documented in default/emulator-status/README.txt; the ordinary
CUzeBox fixture only supplies USART0 TX readiness. These fixtures do not
qualify the physical ESP, grant timing or high-speed receive path.

Project follow-up: fix CUEX SBI/CBI timer-flag handling
----------------------------------------------------
Resolved in primary CUEX and the isolated Uzenet bench checkout on2026-11-22;
the older prebuilt USART1 fixture still needs regeneration. Both cu_avr_n.h and
cu_avr_e.h previously used whole-register read/modify/write for TIFR1. On ATmega644P,
SBI/CBI must affect only the selected bit, including write-one-to-clear flags.
With TIFR1=0x27, SBI TIFR1,OCF1A must produce0x25 (old CUEX produced0x00);
CBI must leave0x27 (old CUEX produced0x02). Both retain the correct two cycles.
The isolated fix passes512 flag/bit/opcode cases across both decoders plus
newly raised flags, whole-byte writes and ordinary/PINx controls; old switch
and table decoders each fail the new regression. Both Timer1 clock models pass.
Replay behavior base is20261122; old identified movies are rejected before
CPU mutation. Native state layout remains unchanged. Only the older prebuilt
USART1 fixture still needs this correction when regenerated.
BL6 enables only Timer1 compare-A interrupts, so its native smoke tests pass
without proving that the other flags are preserved. The firmware optimization
remains valid on the 644P; fixing CUEX costs no bootloader flash bytes.
Probe source: /tmp/bl6-cuex-timer-flag-audit/probe.c (both decoders reproduced).
Hardware reference: Microchip ATmega164P/324P/644P datasheet, I/O Memory:
https://ww1.microchip.com/downloads/en/DeviceDoc/ATmega164P-324P-644P-Data-Sheet-40002071A.pdf
ATmega644 section6.4 confirms the same rule for this physical bench's non-P MCU:
https://ww1.microchip.com/downloads/en/DeviceDoc/doc2593.pdf
Evidence: default/hardware-20261121/emulator-timer-flags-qualification/
Primary checkout regression/build: default/hardware-20261121/emulator-timer-flags-primary/

Remote catalog receive/read primitives remain test-only. Adding them to the
earlier normal profile used 3852 bytes before menu integration; they are not combined
with the 3970-byte status profile. The
check-catalog/measure-catalog/measure-network targets relocate ONLY their
nonbootable test ELF into extra application space; they never generate HEX.
The production image remains within 0xF000..0xFFFF. measure-sdwrite now
matches production because the compact writer is already included.

Remote browser direction (not implemented)
------------------------------------------
Use 9600 for discovery, then switch directly to one fixed fast loading baud;
there is no 115200 intermediate stage. Download sixteen UZE headers through
the existing CRC-checked staging receiver while the loading renderer is active,
then browse the 8 KiB page from SPI RAM using the existing icon/details UI.
Use 16-bit page addressing/counts. The server resolves the selected ROM and
installs its complete original-named UZE, including appended assets, before
the existing SD flash path runs. See UNFS.txt for transport work still needed.

Official UART0 hardware bring-up (2026-11-22)
---------------------------------------------
UART0/m644 and optional UART1/m644p pass 80 linked-instruction check groups
across normal/status/fast/grant builds. USART1 loadable bytes are identical to
those before UART selection; UART0 changes only register operands and eight
startup table entries. The grant profile remains 4078 bytes (18 free), with
unchanged fixed BL5 entries and 0x6000 marker. Build-option stamps prevent a
cached object from silently selecting the wrong UART/MCU.

Bench run 85 temporarily installed grant/UART0 at the real F000 address. D0
captured three 0x1e discovery bytes in 20 seconds with no framing errors and
a median 104 us bit period. Paired scope CH1 captured 227845 sync falling edges
in 14 seconds, no unexpected line intervals and a maximum gap of 64 us at
2 us sampling resolution. This validates idle/discovery sync, not pixels,
full-duplex transfers, external SPI RAM or 3.58 Mbaud on this hardware.
The original AVR/BL5/EEPROM/fuses/lock and scope settings were restored and
verified; the ESP firmware remains 7a9af5b9. No ESP flash or SD write was issued.

Follow-up: measured discovery spacing was 9.659..9.673 seconds. Uart_Poll
counts foreground passes rather than elapsed video frames; repeated SD/theme
initialization can stretch that interval. Qualify a bounded retry schedule
against this baseline before changing timing or shrinking the receive path.
SPI RAM presence is still unconfirmed. The CUEX timer-flag and advancing-worker-
clock follow-ups remain open. Evidence: default/hardware-20261121/bl6-uart0-*.

Bounded SD/theme retries (2026-11-22)
------------------------------------
An unusable card or missing theme previously restarted SD setup on every
selector pass, stretching the foreground discovery counter. Retry only on
its probe iteration. Uart_Poll already returns that counter in r18; the frame
wait and interrupt handlers preserve it. CPI/BRNE add four bytes, no SRAM or
interrupt work. The ready-card browser, startup autoflash and incoming service
entry retain their paths. A card/theme becoming usable is retried within the
next 60 foreground frame polls, plus the card operation itself.

Current sizes are normal3782, status3974, fast4054 and grant4082 bytes. Grant
has14 bytes free and retains the fixed BL5 ABI/version6000. Both UART choices
pass363 linked scheduler cases per profile, real sender/frame-wait execution,
ISR register preservation and a negative control using the preceding image.
Layout, handoff, required-byte receive, navigation, fonts, status, video,
fast/grant transfers, baud transitions and CRC-gated upload checks also pass.

Hardware runs86 and88 each captured18 clean discovery bytes in20s. Median
spacing was1.1324295s and1.1324290s, versus9.666139s in run85 (8.54x more frequent).
D5/SPI-clock activity occupied12.75% and12.85% of10ms windows, versus86.4% before;
this is observed transition occupancy, not a decoded SPI byte rate. Both14s
scope windows had no unexpected sync gaps at2us resolution. The original
AVR/BL5/EEPROM/fuses/lock and scope were restored after each trial. ESP7a9af5b9
is unchanged. Run87 failed at ISP USB sign-on before erase/BL6 installation;
its failure and verified recovery are retained, not counted as a capture pass.
Evidence: default/hardware-20261121/bl6-retry-*.

Next: exercise incoming UART0 boot service over a pre-established ESP TCP
connection, including the unavailable-SPI-RAM path, before qualifying high-baud
transfers. SPI RAM presence remains unconfirmed. Video pixels/audio, remote
catalogue/update flows and broader performance/emulator work remain separate
qualification tasks; this change proves the idle retry/discovery improvement.


2026-11-22: incoming UART0 boot-service hardware qualification

Run93 completed an empty CRC16 X exchange through the installed ESP7a and
unchanged4082-byte BL6: 9600 greeting, nominal3579545-baud grants/command,
checked completion, and return to9600/discovery. Both UART wires captured at
12MS/s. The0/65536 RAM probe passed; full RAM/bulk payload/SD writes remain
unqualified. After video startup,208316 sync edges in12.8s had no unexpected
periods. The first18us startup interval remains recorded; pixels/audio were
not measured. Attempts89/91/92 retain their original failed status.

Original AVR/BL5/EEPROM/fuses/lock and scope restored; ESP7a unchanged.
Bench helper packages as one paddedBL6TUN.UZE with its boot dependency.
Next: CRC-only bulk staging test, precise fast-baud scope capture, and trace
the repeated roughly4.1s host-prefix/greeting delay outside the short AVR
entry interval. CUEX timer-flag/clock follow-ups remain open.
Evidence: default/hardware-20261121/bl6-tunnel-qualification/qualification.json


2026-11-22: high-baud SPI staging bug fixed and measured on hardware

The direct UART-to-SPI path left the final write's SPIF flag set. The next
READ opcode could consume that old completion, read too early and corrupt its
address sequence. One IN SPSR before closing the write observes SPIF; the next
SPDR write clears it. This adds two bytes in FAST_RX only: fast4056, grant4084
(12 bytes free in grant); normal3782/status3974 are unchanged. The fixed BL5
SD/FAT/SPM table, version6000 and browser/update features remain intact.
ATmega644 datasheet2593O section16.5.2 specifies the read-status/data-access
sequence: https://ww1.microchip.com/downloads/en/DeviceDoc/doc2593.pdf

Run95 failed its first staged CRC. Run96's diagnostic returned FF readback,
correct header/received CRCs and zero UART errors. Run97 recorded real AA/55
probe values; its status-register observation also made readback work. The
minimal production fix then passed linked negative/positive checks and run99:
seven CRC-checked payloads totaling86784 bytes, including65535 bytes, exact
independent UART capture and return to9600/discovery. The temporary V dispatcher
adds six bytes after production receiving/CRC code; it cannot write SD or flash.
The RAM presence question is resolved for these transactions; this is not an
exhaustive128-KiB capacity/data-retention qualification or independent MISO capture.

Run99's65535-byte payload:569.168ms on the wire,305.314ms readback/CRC before
the next grant,875.733ms header-to-completion. Short uninterrupted bursts run
at approximately364KB/s, while long-payload reception averages115KB/s because
of inter-burst gaps. Run98 had similar timings and matching AVR CRCs, but keeps
its failed qualification status: its original analyzer missed quantized start
edges. A corrected post-hoc replay is retained separately; run99 used the new
checks declared before capture. Sixteen decoder tests and damaged-wire negative
controls cover the correction. ESP UART uses an80-MHz integer divider22 for the
requested3579545 baud; the two directions are decoded at their own rates.

Paired scope: zero unexpected sync periods in the declared1.1..13.9s window;
startup is retained separately, not silently excluded from the raw evidence.
Independent acquisition clocks differ by approximately89ppm. Shared slow UNFS
prefixes calibrate their relative clock; the return GO is excluded from fitting
and independently checked within10us. This is not absolute baud calibration.
No SD writes, application flashing, TLS, picture pixels or audio qualified here.
Original AVR/BL5/EEPROM/fuses/lock and scope settings restored; ESP7a9af5b9 unchanged.

The smaller instruction model now retains sticky SPIF across new writes and
rejects the old firmware. The isolated emulator already implements this SPI
behavior and its register checks pass. The CUEX SBI/CBI correction is now in
both checkouts (see the resolved follow-up above); advancing worker-clock
calibration remains open. Next investigate512-byte ESP pump gaps,
then qualify actual SD/programming paths with recoverable fixtures.
Evidence: default/hardware-20261121/bl6-stage-qualification/qualification.json
Chart: default/hardware-20261121/bl6-stage-qualification/bl6-staging.png

2026-11-22: ESP throughput candidate ready; hardware comparison pending

ESP e377be12 skips a redundant task wakeup during already-queued boot payloads.
It adds16 flash bytes, no RAM/config change; native, sanitizer and old-code
negative checks pass. No BL6 code change. Hardware benefit is unmeasured.
Single _ESPBST.UZE (candidate plus qualified rollback) is staged on SD.
The read-only preflight independently verified installedESP7a9af5b9. AVRISP
disappeared during final restoration verification, then returned. The separate
read-only recovery audit verified all original memories and released ownership.
The original failed unit101 verdict is preserved. Candidate102 then stopped
on the first SD block-read command before issuing any ESP commands; its original
AVR and scope restoration passed. No candidate was installed. Prepared103/106
remain gated and unused, and recovery104/105 remain reserved.

Measured65535-byte baseline arrival spends388.535ms in gaps over100us and
180.634ms sending/in smaller gaps. The predominantly512-byte bursts are the
next optimization target; their source is still a hypothesis to measure.
Chart: default/hardware-20261121/boot-throughput-development/baseline99-bursts.png

2026-11-22: SD read failure isolated to reported card-lock state

Read-only diagnostic108 initialized successfully27 times, but all27 BL5 reads
and27 raw CMD17 calls failed. Raw R1 was04 at every configured SPI divisor,
including128. This provides no evidence that lowering the clock cures the fault.
Diagnostic109 compared BL5 and independently encoded commands at divisor128.
All seven CMD13 status queries returned R1=00, second byte01 (CARD_LOCKED).
CSD/CID reads passed CRC16 and agreed across both paths and a fresh independent
initialization. All six CMD17 attempts were rejected with04. Stop-transmission,
512-byte block length and disabling command CRC did not restore reads.
No SD data writes, lock/unlock, erase or ESP commands were sent by these tests.
Both tests restored original AVR/BL5/EEPROM/fuses/lock; scope was untouched.
The cause of the card's lock state is unknown. Do not format or force-erase it.
SD-backed ESP installation is deferred; RAM-only network measurements can run.
Tests ship as single padded SDCMD.UZE and SDSTAT.UZE with dependency=protocol.txt.
Evidence: default/hardware-20261121/sd-command-108/ and sd-status-109/.
The updater runner now records an audited early SD failure without waiting for
the stage5 scope trigger. It retains passed=false and cannot qualify an install.

Fresh unchanged-ESP baseline110 passed all86784 UART-to-SPI-RAM bytes, CRCs,
grants/exit and settled sync checks. The65535-byte payload arrived in565.731ms
(115841B/s); CRC/readback added305.310ms, command total872.352ms. This repeats
run99 within0.61%; the512-byte burst gaps remain. It does not measure SD/SPM.
Original AVR and scope restored; ESP candidate e377be12 remains uninstalled.
Frozen manifests: default/hardware-20261121/sd-lock-qualification/qualification.json
and boot-throughput-baseline110-qualification/qualification.json.

2026-11-22: Replacement SD card did not initialize (run113)

The user replaced the card and reports three .uze files. The earlier locked-card
results apply only to the removed card. Run111 stopped during ISP backup
verification, before any target write. Two read-only checks at an 8 us ISP period
then matched the original AVR state. Run113 used that slower period throughout
and restored and verified the original AVR, EEPROM, fuses and lock settings.
Its diagnostic report is valid, but both SD initialization paths failed; command
replies and data tokens were zero, with no valid CSD, CID or sector data. This
does not establish the replacement card's lock state or the cause of failure.
No SD data writes or ESP commands were sent by the diagnostic; scope settings
were unchanged. A console power cycle with the card inserted is pending before
another read-only test. Evidence: default/hardware-20261121/sd-status-113/.
