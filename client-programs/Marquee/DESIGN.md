# Marquee: design (draft)

*Working title.* An original online deathmatch first-person shooter for the
Uzebox. Its world is 2.5D: sectors with their own floor and ceiling heights,
plus mirrors. The ESP8266 coprocessor renders each frame. The ATmega644 shows
the frames, plays sound and reads the controller.

There is no single player and there are no monsters. Up to 4 players share
one map.

## Setting

The map is a night-time city block built around an old cinema. It is our own
layout and our own art. It should have:

- A street with a parked delivery truck you can climb onto.
- A cinema foyer with a ticket booth and stairs to a projection booth. The
  booth overlooks the auditorium.
- An auditorium with raked seating, a stage and a screen.
- Rooftops reached by fire escapes, with a billboard and a water tower.
- A washroom with a wall of mirrors, and a dressing room with a mirror.
- Glass and grates you can see through: sector portals with masked
  textures.

These are common action-game themes. We copy no names, layouts, textures,
sprites or sounds from any existing game.

## The whole pipeline in one picture

```
 server sidecar (PC)            ESP8266 (UzeNet firmware, coproc mode)        ATmega644
 ───────────────────            ───────────────────────────────────────        ─────────
 30 Hz authoritative sim  UDP   VM program (vmcc):                     UART    CCC video kernel
 same movement C code   <────>   - client prediction (same C code)    3.58M   from SPI RAM
 4 seats, hit-scan,      UMX1    - portal renderer + mirrors          <────>   blanking-window
 rockets, pickups                - emits raster op lists (SYS FB_DRAW)         strip receive
                                 native raster ops -> 8bpp FB                  HUD, sound, pad
                                 FB_READ_LINES -> 4x4 two-colour blocks
```

## Display: the UzenetTube CCC kernel

UzenetTube's display code (`client-programs/UzenetTube/avr/src/video_ccc.S`)
is kernel-free. It works like this:

- The frame lives in SPI RAM and is drawn as 4x4 blocks of two RGB332
  colours, 4 bytes per block.
- The frame is drawn at 192x144.
- A blank line leaves about 1450 cycles free for the main loop; an active
  line leaves almost none.
- The UART can be read only in vertical blanking.

We lift that code instead of the Uzebox kernel.

**What limits us is bandwidth, not the renderer.** At 3,579,545 baud the UART
carries 22.75 bytes per scanline. UzenetTube gets about 15 bytes per blank
line after polling and framing. Every frame of a shooter changes everywhere
while you turn, so deltas don't help. The view has to be small enough to
send whole frames:

| 3D view | Blocks | Bytes per frame | Active lines | Blank lines usable | Bytes per field | Frame rate |
|---|---|---|---|---|---|---|
| 192x144 (full) | 48x36 | 6,912 | 144 | ~96 | ~1,450 | ~12 fps |
| 160x96 + 16-line HUD | 40x24 | 3,840 | 112 | ~130 | ~1,950 | 20 fps |
| **128x80 + 16-line HUD** | 32x20 | 2,560 | 96 | ~150 | ~2,250 | **30 fps** |

The recommended view is 128x80 at 30 fps: one new frame every 2 fields,
with margin. The view is centred, with a border on each side.

The HUD is not streamed. The 644 draws health, armour, ammo, frags and a
kill feed into the HUD block rows in SPI RAM itself, and only when they
change. The weapon in your hands is part of the rendered view.

**Input-to-screen latency** is pad, then the ESP (about 1 ms), then render
(about 10 ms), then 2 fields of transfer: about 45–50 ms locally. Network
latency affects only other players, because your own movement is predicted
on the ESP.

### About PA7 timing

I checked whether PA7 could time the bursts. The current firmware can't do it:

- PA7 `TX_ARM` replays only bytes that the 644 itself staged. It can't send
  rendered data.
- The ESP polls PA7 only about once a millisecond, about 16 scanlines, so
  it isn't scanline-accurate.
- While a normal UzeNet session is active, the PA7 modes aren't serviced at
  all.

UzenetTube's method works today at 3.58M with 0 overruns, so we start with
it:
1. During blanking, the 644 sends a short request.
2. The ESP answers with one strip of blocks.
3. The 644 writes `UDR0` straight into the SPI RAM framebuffer, about 18 of
   the 80 cycles per byte.

A GPIO-interrupt PA7 trigger on the ESP would save the request bytes, about
5%. That's a possible later firmware change, not a dependency.

## Rendering on the ESP

The renderer is a portal engine written in C, compiled with vmcc, and run as
a VM program:

1. Start in the sector the camera is in. Clip each wall to the view and
   project it. Draw solid walls, and recurse through portal walls with a
   narrowed column window.
2. For each column keep a top and bottom clip, and a depth for sprites.
3. Floors and ceilings are horizontal spans per sector, at each sector's
   own height.
4. Players, projectiles and pickups are drawn last, as scaled billboards
   clipped against the column clips. Players have 8 rotations.

The VM computes per wall and per column. Per-pixel work belongs in native
code, and a VM program can't write the framebuffer directly: it can only
issue the existing framebuffer ops through `SYS FB_DRAW`. Those ops are flat
fills, lines, triangles, unscaled sprites and mode 7, which can't texture
walls efficiently. So we need **four generic raster ops** in the firmware:

| Op | What it does | Why it's generic |
|---|---|---|
| `TEX_COLUMNS` | A batch of vertical texture runs. Each is `{x, y0, y1, tex slot/col, v0, dv, light}` | Any raycaster, portal engine or voxel renderer draws columns |
| `TEX_SPANS` | A batch of horizontal texture runs. Each is `{y, x0, x1, u0, v0, du, dv, light}` | Floors, ceilings, and mode 7-like planes at any height |
| `SPRITE_SCALED` | A sprite scaled to `w x h`, clipped per column against a depth/clip buffer, flippable | Billboards in any 3D view; also zoomed 2D sprites |
| `LIGHT_TABLE` | Selects a 256-entry colour remap per light level (fog, flashes, damage tint) | Palette effects for any renderer |

These are the same building blocks every 1990s software renderer used. None
of them knows about sectors, portals or mirrors. Batching 100+ columns into
one `SYS FB_DRAW` keeps the VM overhead per wall small.

The framebuffer (128x80 8bpp, 10,240 bytes) is allocated on the ESP heap
apart from the arena, so it doesn't count against the slots. The arena
holds code, data and art. Online it is 8 KiB by default; the UMX1 UDP mode
(TLS closed after login) allows up to 32 KiB. Measured from the milestone 2
prototype:

| Use | Bytes |
|---|---|
| VM code | 8,162 |
| VM data: map, sine table, op buffer, clip and plane arrays, stack | 9,208 |
| Placeholder art: 9 wall textures, 4 flats, sky, player sheet, 12 light tables | 22,528 |
| Total | 39,898 |

That is over 32 KiB, so art has to be paged per area. Wall textures can sit
in SPI RAM or ESP flash and be loaded into the atlas slot by region. A
smaller op buffer and plane arrays in bytes would save about 2 KiB of data.

Assets are kept in ESP flash (`FLASH_WRITE` once, `FLASH_LOAD` into a slot),
so they don't cross the 644 link at every level start.

### Mirrors

A mirror is a wall marked as a portal into a reflected world:

1. Reflect the camera position and its forward and right vectors across
   the mirror's wall line. A point on the mirror projects to the same
   screen position from both cameras, so no screen flip is needed. The
   reflection reverses the winding, so walls swap endpoints and sprites
   use `FLIP_X`.
2. Render the mirror's sector again from the reflected camera, inside the
   rows the mirror occupied, skipping the mirror wall itself.
3. The mirror pass is one light level darker, as a tint.
4. Your own player sprite is drawn in the reflection. That's the only time
   you see yourself.

The rules that keep this affordable:
- Mirrors don't recurse: a mirror seen inside a mirror shows a flat colour.
- A mirror reflects only its own room (plus portals out of that room, up
  to a small budget).
- Mirror rooms are kept small.

Where a mirror fills the view, the cost is about 2x render time, which still
fits in the 33 ms frame.

### Map format

Maps are compiled on the PC from a text or JSON description into a compact
binary of sectors, walls, textures and spawns:

- Points are 16-bit integers.
- A wall has a texture, an offset, a flag for portal, mirror, masked or
  impassable, and a link to the next sector.
- A sector has floor and ceiling heights, textures and light.

Later, a simple browser map editor could produce the same text format.

## Netcode: server-authoritative, 4 seats

A deathmatch with hit-scan weapons needs one authority. Lockstep is what
held MegaDoom to about 20 Hz over the internet.

- **Transport.** The game runs in UzenetTube's mode: UMX1 UDP after TLS
  login, with the coprocessor active, using a UMX stream to a game sidecar.
  The UzeNet Room lockstep profiles aren't serviced in this mode, so we
  don't use them.
- **Server.**
  - A sidecar process simulates at 30 Hz, like Room's Jump'n Bump arena.
  - Clients send `{seq, buttons, turn, ack}` each tick, with 2 redundant
    past inputs.
  - The server sends snapshots: up to 4 players × about 12 bytes, plus
    projectiles and events.
  - That's about 3–4 KB/s per client each way.
- **Shared code.** The player movement and collision code is a single C
  file, compiled natively for the server and by vmcc for the ESP. The ESP
  predicts your own movement and corrects it when snapshots arrive. Other
  players are interpolated about 100 ms behind.
- **Hits.** The server checks hit-scan shots with lag compensation by
  rewinding to the shooter's view time.
- **Bots** are optional and use the server's own input path to fill empty
  seats.

## Weapons

A combat knife that everyone always carries, then six guns, weakest first.
Everyone spawns with the knife and the shotgun. Starting
numbers, to be tuned in play: times are at the 30 Hz server tick. Health is
100, and armour (up to 100) absorbs two thirds of each hit until it runs
out.

| # | Weapon | Kind | Damage | Spread | Fire rate | Load, reload | Move speed |
|---|--------|------|--------|--------|-----------|--------------|------------|
| 0 | Combat knife | melee, traced 40 units | 65 | none | 1 per 0.45 s | none | 105% |
| 1 | Shotgun (spawn) | pump, 8 pellets | 8 each, 64 max | small, ±3° | 1 per 0.6 s | tube of 8, 0.4 s a shell | 100% |
| 2 | Coachgun | side-by-side double, 2 × 10 pellets | 9 each, 90 a barrel, 180 both | wide, ±8° | both barrels in 0.25 s | 2, then 2.5 s to reload both | 100% |
| 3 | SMG | 9 mm automatic, hitscan | 12 | ±1.5°, growing to ±4° held | 12 a second | 30, 2.0 s | 100% |
| 4 | Plasma gun | projectile, 420 units/s, small splash | 20; splash 10 within 24 units | ±0.5° | 15 a second | cells: 50 a pickup | 100% |
| 5 | Rocket launcher | projectile, 300 units/s | 100 direct; splash up to 90 within 96 units, half to yourself | none | 1 per 1.2 s | 1 in the tube; carry 10 | 90% |
| 6 | Particle cannon (super weapon) | hitscan beam | 150 | none | 1 per 0.5 s | cells: 10 a pickup | 85% |

- **Combat knife:** high damage, but you have to be right on someone.
  Swinging is quicker than reloading anything else.
- **Shotgun:** dependable at close range; tight enough to reach across a
  room.
- **Coachgun:** a close-range finisher. It can fire one barrel or both at
  once, then has a long reload.
- **SMG:** steady damage at range; spread grows if you hold the trigger.
- **Plasma gun:** rapid fire with dodgeable bolts. It hits harder per
  second than the SMG, but only if you lead your target.
- **Rocket launcher:** splash damage and rocket jumps. It slows you only a
  little, and you have to plan around its reload.
- **Particle cannon:**
  - one pickup per map, on a long respawn timer (90 s);
  - kills from full health and no armour in one shot, and through armour
    in two;
  - its beam shows where the shot came from, and lingers for a few frames.

Rendering (vm/render.c, `fire_weapon`):
- The game sends each player's `weapon` and `fire`. The VM makes the
  effects for everyone's shots, and draws the viewer's weapon with its
  muzzle flash (behind the barrel) and recoil. The knife's second frame is
  a slash that sweeps across instead of a flash.
- Hitscan weapons are traced through the sectors for their effects: a flash,
  a spark and dust where each shot lands. The shotgun shows 3 traces, the
  coachgun 5, the SMG 1.
- Plasma bolts fly at 14 units a frame with cyan sparks behind them, and
  burst on walls, floors and ceilings.
- The cannon's beam is a chain of 32-unit segments laid along its trace. Each
  segment is clipped to its own sector's snapshot and drawn as textured
  columns through the beam's cross-section (slot SLOT_BEAM). The beam thins
  and cools over 7 frames. A small blast marks where it lands.
- Damage, ammo, reload timers and lag-compensated hits belong to the server
  (milestone 4).

## Sound

The 644 plays sound effects from samples in its own flash or SPI RAM, on
events the ESP forwards from snapshots: shots, pickups, deaths, footsteps
of nearby players. Sound reuses the kernel's per-scanline PWM sample output.
There's no music during play, at least at first.

## Milestones

1. **Firmware raster ops.** `TEX_COLUMNS`, `TEX_SPANS`, `SPRITE_SCALED`,
   `LIGHT_TABLE`, with tests in `tests/test_coproc.c`, mirrored into
   cuzebox-ex. Also a `FB_READ_LINES` pack mode that emits the CCC byte
   layout directly, so the 644 needn't reorder BTC4.
2. **Renderer on the PC.** The VM renderer, built natively through
   `vmcc.h` against a host copy of the raster ops. It writes PNG frames of
   a test map, mirrors included. This is the fast loop for engine work.
3. **On hardware or emulator.** The renderer runs in the real VM. A 644
   client with the CCC kernel, strip transfer and pad input walks a test
   map at 30 fps in cuzebox-ex.
4. **Deathmatch.** The sidecar server, prediction, snapshots, weapons
   (fists, pistol, shotgun, rocket launcher) and respawn. Four players
   online.
5. **Content.** The cinema block map, textures, player sprites, weapons,
   HUD and sounds.

## Status

**Milestone 1:** firmware raster ops and the CCC pack mode in PR #38
(cuzebox-ex mirror still to do).

**Milestone 2, done as a prototype.** `vm/` is the renderer in the vmcc C
subset: portals, steps, sky, floors and ceilings as spans, lighting by
distance, players clipped per column, and one mirror per frame. `make
shots` renders 11 test shots and a 90-frame walk twice: natively, and on
the real coprocessor VM through `VM_STEP`. The two sets of frames match
byte for byte. It then writes PNGs showing the 8bpp frame beside the CCC
frame as the 644 would display it.

VM cost per frame, measured in VM instructions:

| Frames | Mean | Max |
|---|---|---|
| 90-frame walk | 124,000 | 230,000 |

That's 3.7M to 6.9M instructions a second at 30 fps, on top of the raster
ops. vmcc keeps only 4 locals per function in registers, and the per-column
loop spends most of its time on stack loads and stores. A register
allocator in vmcc is the main lever. Next is the ESP-side measurement in
milestone 3.

Build and run (needs python3 with Pillow):

    make shots     # writes build/native/*.png, contact.png, walk.gif

`marquee_host --dump` prints the op batches; `--profile` (VM mode) writes
a per-word instruction histogram to `profile.txt`.

## Decisions (2026-12-22)

- View: 128x80 at 30 fps, with a 16-line HUD.
- The firmware raster ops are built in this effort, as their own firmware
  change.
- Art: Claude makes original placeholder art first; it can be replaced
  piece by piece later.
- Art direction: dark and gritty, hand-pixelled. Outlined, beveled blocks;
  copper and brass; navy shadows against warm fullbright lamps; a
  first-person weapon and a riveted status bar. Players are humans in body
  armour, not robots. All original, though the mood follows a reference the
  user picked.
- Effects are particles simulated in the VM (vm/render.c): rockets with
  smoke trails, and explosions made of fireballs that cool from white to
  red to lit smoke, plus sparks and smoking debris under gravity. The game
  only sends `fire`. Particles are clipped and depth-sorted with players
  and show in mirrors. Fire is drawn unshaded; smoke takes the room light.
  Distance level of detail (fx_visible): particles behind the camera, off
  the side of the view or under 2 px wide are skipped before any projection
  work, and below 8 px only every other fireball or smoke puff is drawn.
  The firmware's PHYS_BATCH (0x18) is not used: it is a 2D tile-grid command
  a VM program cannot issue, and simulating particles is a small part of
  their cost; drawing them is most of it.
  Keep one rnd() call per statement: gcc and vmcc evaluate function
  arguments in different orders, and native and VM frames must match.
- Maps use the full sector model: walls at any angle and per-sector floor
  and ceiling heights. Sectors must be convex for now (gen_map.py could
  split concave rooms automatically).
