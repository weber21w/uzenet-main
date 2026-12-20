# Pass 234: frontend and online racing

Boot opens a title screen with LOCAL and UZENET. LOCAL setup offers SOLO,
TWO PADS, HOST and JOIN; HOST/JOIN use the existing direct 9600-baud cable.
Setup also selects Easy/Normal/Hard AI and Center/Ahead/Far camera. Up/down
selects a row, left/right changes its value, A or START proceeds, B returns.
Track preview shows the installed track's starting straight. Only one track
is currently installed. SELECT + START exits a race to the title screen.

Race controls remain B for throttle, left/right steering, START for shared
restart, A for shared AI difficulty, and SELECT for the local camera. With
TWO PADS, controller two drives green. The cable host controls shared difficulty;
the joiner's local choice is replaced by the host's setting at handshake. Cable host drives red; join drives green.

## UzeNet

The online client uses the current MegaBomber Room protocol, with its own
eight-byte identity **RCPROAM1**. It does not identify as MegaBomber. Each
console owns one human seat; two to four consoles can race, with AI filling
unoccupied seats. Red/green/blue/white map to Room's stable four slots.
The lowest occupied slot chooses setup and confirms the track; other clients
wait for authoritative STATE. STATE supplies membership, difficulty and seed.
The client ACKs STATE, sends GAME_LOADED, then uploads owned pad bytes and
advances only on canonical FRAME_DATA records. Restart and difficulty events
travel inside that same shared input stream. AI runs in canonical car order,
with a seed reset and red's progress as the common rubber-band reference.

The ESP8266 must already have working saved Wi-Fi, endpoint and certificate/TLS
configuration, as for MegaBomber. This ROM releases ESP reset and enables
9600-baud UART polling. It does not provision credentials. Cable mode holds
ESP reset low. The scanline UART helpers keep their existing 26/30 clocks;
RX is now 32 bytes and TX eight bytes, with partial writes supported.

Apply `tools/uzenet_rcproam_profile.patch` to the current UzeNet repository,
or run `tools/install_uzenet_rcproam_profile.py` against
`uzenet-room/uzenet-room-server.c`. The two-line entry selects Pair8, one-byte
inputs, four fixed slots, mask beacons, and the existing 4096-frame server
queues. Unknown ROMs use a different generic protocol, so this entry is
required. Also apply `tools/uzenet_rcproam_server_fixes.patch` (or its
installer script). Sustained TLS tests exposed concurrent SSL reads/writes in
the existing server: the fix serializes both access and read error capture,
and ignores SIGPIPE so a departing socket cannot kill the service. A profile
flag aborts RC Pro-Am rooms when a member explicitly leaves or disconnects;
apply `tools/uzenet_rcproam_disconnect.patch` after the TLS/leave patch when
installing from patches. The installer applies all three changes. This prevents
a freshly reset console from reclaiming an old running race. MegaBomber keeps
its existing reconnect policy. Rebuild and deploy the Room service using that repository's normal
procedure. This task does not deploy or restart a remote service.

Join all participating consoles before confirming the host's preview.
The current endless race has no round-end admission barrier; a console joining
an already running room is not admitted to that race. Leave and start a new
room to change membership. A dead transport or full input queue shows LINK
ERROR and allows B to return. Cable waits remain cancellable with B.

## Memory and rendering

Menu text is copied from the 5x7 font in the SPI GUI bank (Pass 236) into the
32-tile RAM pool.
The menu map occupies SPI RAM 0x4800..0x4b1f, and a 255-record online input
FIFO occupies 0x5000..0x53ff. They do not overlap the track, countdown band,
quad map or audio. Rendering is disabled while rebuilding menu data; UART
service continues between rows. Camera preparation and sprite composition
remain O2, while the menu state machine uses Os. Ordinary C units use LTO
and shared prologues; raster assembly is unchanged and linker relaxation
is not enabled.

The banner layouts use lossless shared-row RLE. Packed car source-frame
selection uses quadrant arithmetic checked against all 64 original table
entries. Bounded AI control fields save nine SRAM bytes across three drivers.
The title/setup/preview image is `assets/frontend_preview.png`; it is rendered
from the actual C menu output and installed track pixels, not an emulator capture.

## Validation

`make validate` includes the real menu renderer across all settings, two- and
four-console online input replay across 66,000 frames, command ownership,
STATE ACK/loading order, event-valued payload bytes, pending control events,
200 queued frames, overflow, timeout and room-left handling. Existing cable
physics/contact/AI replay, steering, audio and raster checks remain included.
The linker map is checked against the 60 KiB bootloader application limit and
at least 220 bytes of free SRAM for stack.

The actual C client also runs against temporary local Identity and Room
daemons over certificate-authenticated TLS in WSL. This checks matchmaking,
authoritative STATE, ACK/loading, 300 identical gameplay frames, and explicit
peer leave and a dropped connection. Existing MegaBomber Room contracts,
stateless TLS, multiple local players, late admission and solo-start regressions
also pass. It is a local TLS session rather than a deployed Internet service.
Physical ESP multiplayer, cable gameplay and emulator raster/menu behavior
still require device testing.

Final application flash is 61,390/61,440 bytes; actual SRAM allocations leave
221 bytes for stack. The packed `default/RcProAm.uze` is 1,099,264 bytes.
