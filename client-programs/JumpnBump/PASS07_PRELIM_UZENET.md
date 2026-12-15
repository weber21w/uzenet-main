# Recovery pass 07 - preliminary MegaBomber-style UzeNet client

This pass adds an optional UzeNet build without changing the four-rabbit local
or direct-cable game.  The client is intentionally based on the current tiny
MegaBomber Room contract rather than the older AT-command-heavy UzeNet clients.

## Bootstrap ownership

The game assumes the provisioned ESP8266 already owns Wi-Fi, the saved TLS
connection and certificate identity.  Jump'n Bump does not contain a hostname,
device code, credential store, `AT+CIPSTART`, or TLS setup code.

The game starts USART0 at 9600 and uses the normal Uzebox buffered UART API.
Room repeatedly advertises `!M network_mask local_mask`; that beacon lets a ROM
boot after the ESP/TLS connection already exists and still discover the current
four-slot match state.

Jump'n Bump identifies as the unique eight-byte ROM ID `JUMPNBMP`.

## Match setup

The preliminary client owns one local controller.  It sends:

1. `ROM_IDENTIFY` + `JUMPNBMP`
2. zero auto-filter bytes
3. `CHECK_RSVP` using the same fixed/public four-slot scheme as MegaBomber,
   but requiring at least two network humans before starting
4. fixed input format: one byte x four canonical rabbit slots
5. `MATCH_READY_EX`
6. `STATE_ACK`
7. `GAME_LOADED`

Room supplies an authoritative one-byte seed and network-human mask. Every
seat absent from that mask remains one of Jump'n Bump's deterministic bots, so
the simulation always retains all four rabbits. The preliminary server profile
disables mid-round late join until Jump'n Bump has a real round/sync barrier.

## Gameplay transport

Each local input is reduced to three bits: left, right and jump.  The client
sends a fixed record of five bytes per sample:

    3E P0 P1 P2 P3

Only the locally owned seat is nonzero.  Room replies with:

    45 P0 P1 P2 P3

At 60 Hz this is at most 300 bytes/sec in each direction, well below 9600-baud
8N1 capacity.  No AVR-side packet FIFO is required; the existing 64-byte RX and
16-byte TX kernel UART rings absorb scanline/foreground timing variation.

The client also retains the small adaptive field cushion concept from the direct
link.  It normally runs at a one-field lead, but may build up to 31 additional fields
(about 0.52 s at 60 Hz) before capture is capped. After eight early-ready
frames it suppresses one capture to pay back one field.
It never executes two physics updates in one video field.

## Renderer and deterministic state

UzeNet does not change the Mode-3 sprite budget:

- `RAM_TILES_COUNT = 39`
- `MAX_SPRITES = 23`
- four rabbit metasprites remain active

The server seed reinitializes the gameplay PRNG before the synchronized match,
so respawns and all bot decisions remain identical on every console. Rendering
and camera position remain local-only; the camera follows the first seat owned
by this device.

## Room server profile

Current Room recognizes the fixed-slot host policy by authenticated ROM ID.
The companion patch in `server/uzenet-room_jumpnbump_profile.patch` adds
`JUMPNBMP` with the same fixed-four-slot/one-byte-input host profile used by
MegaBomber.  Without this server profile, Room intentionally rejects the
fixed-slot setup commands for an unknown ROM.

## Build

From `default/`:

    make uzenet

This produces the normal build products and copies `JumpnBump-uzenet.uze`.
Direct cable and UzeNet are compile-time mutually exclusive, while the ordinary
local build includes neither transport object.

## Preliminary limitations

- There is not yet a title/menu UzeNet selector; the UzeNet build connects on
  boot and falls back to local play if setup fails.
- One physical controller/seat per Uzebox is requested for now.
- At least two network humans are required to start. Extra seats that are not
  occupied at start remain bots for that round. MegaBomber-style late join is
  deliberately disabled until round/intermission sync flow is added.
- No live ESP/Room or two-console hardware test was possible in this container.
