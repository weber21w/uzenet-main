# Historical Wolfenduino SPI port notes

This file preserves the earlier port history. For current build instructions
and memory layout, use [ADPCM.md](../ADPCM.md). Old streaming-audio and Make
configuration instructions below are obsolete.

**Current build: ADPCM audio, PAK v2, 4 MiB SPI RAM.** See [ADPCM.md](ADPCM.md) for current build commands, memory layout and validation. MIDI/patch streaming has been removed from the runtime. Later sections describing that older audio implementation are historical.

This Uzebox branch stages game resources from `WOLF3D.PAK` into SPI RAM. The default build includes the complete local `Assets/RawMapsFull` set of 60 maps, all 23 bundled music arrangements, and the existing SFX and sprites.

Do not distribute registered Wolfenstein 3D data files or generated PAKs built from them unless you have the rights to do so.

## Current architecture

### One SD-card file

At runtime the game opens only:

```text
WOLF3D.PAK
```

The PAK has a small directory and stores resources by numeric ID:

```text
0x0000+  levels, one 16 KB level resource each
0x0100+  ADPCM4 music
0x0200+  GUI/background resources
0x0300+  boss sprite resources
0x0310+  player sprite resources
0x0320+  HUD weapon page-blit resources
0x0330+  registered-only enemy sprite resources
0x0340   ADPCM2 sound bank
0x0350   common sprite pixel sheets
```

Loose assets and raw maps are used at build time only.  The Uzebox runtime does not need separate level/image/music files.

### SPI RAM world state

The old approach kept a tiny active actor/item/door set in SRAM and recreated objects when a 16×16 map window streamed in.  This branch instead stores persistent world objects in SPI RAM.

Each enemy, item, and door gets a stable global ID for the current level:

```text
actors: 0-95
items:  0-127
doors:  0-63
```

The object records live in SPI RAM, along with 64×64 cell maps that map a level cell to an object ID or `0xff`.

```text
actor cell map: 64×64 bytes
item cell map:  64×64 bytes
door cell map:  64×64 bytes
```

That makes lookup cheap:

```text
cell -> object ID -> SPI record
```

Persistence is now global to the level.  If a player kills an enemy, opens a door, pushes a secret wall, or collects an item, the SPI-backed object record/cell map changes permanently for that level instance.

### Link cable and UzeNet lockstep

The two-player simulation is now connected to the compact CotD direct-link and
UzeNet transports. `NEW GAME` offers local, link-cable, and UzeNet modes according
to the build flags. See `NETWORK_INTEGRATION.md` for build profiles, EEPROM/SPI
layout, protocol behavior, validation, and current limitations.

Important rules:

```text
- Players must have canonical slots: player 0 and player 1.
- A remote client must not treat itself as “player 0” just because it is local.
- Object activation is based on the union of both players' areas.
- Active actor/door lists are sorted by stable object ID.
- If a bounded list overflows, it keeps the lowest sorted IDs deterministically.
```

This allows player 1 and player 2 to interact with different parts of the map while sharing the same persistent world state.  They can later meet and see the accumulated result.

Rendering is still local-camera-only.  Simulation is shared/canonical.

### 16×16 wall/terrain cache

The 16×16 SRAM map cache still exists, but its role changed.

It is now terrain-only and is kept because wall rendering calls `Map_getTileFast()` constantly.  Reading those tiles directly from SPI RAM during wall casting would be too slow.

```text
m_mapBuffer:    256 bytes
m_streamBuffer: 32 bytes
```

Actors, items, and doors do not live in this cache anymore.

## SPI RAM map

Target: 128 KB SPI RAM, exposed as two 64 KB banks.

### Bank 0: current level/world/music

```text
0000-3fff  current level, 16 KB FX-style tile/id pairs
4000-4fff  actor records
5000-57ff  item records
5800-5fff  door records
6000-6fff  actor cell map
7000-7fff  item cell map
8000-8fff  door cell map
9000-97ff  world dirty/state area
9800-bfff  scratch/temp
c000-ffff  current music stream, 16 KB
```

### Bank 1: resource/cache bank

```text
0000-07ff  optional PAK directory cache
0800-1fff  GUI/background cache
2000-3fff  cold cache / faces / temporary data
4000-5fff  current boss sprite slot
6000-77ff  player sprite slot
7800-7aff  rocket launcher HUD page-blit slot
7b00-7dff  flamethrower HUD page-blit slot
7e00-7fff  knife HUD page-blit slot
8000-82ff  pistol HUD page-blit slot
8300-85ff  machine gun HUD page-blit slot
8600-8dff  chain gun HUD page-blit slot
8e00-95ff  officer sprite slot, registered builds only
9600-9dff  mutant sprite slot, registered builds only
a600-e5ff  staged SFX patch-stream table
e600-ffff  free / future resource cache
```

Only one boss sprite sheet is loaded at a time.  Full builds can pack multiple boss resources, but the level start code selects the current episode/level boss and loads it into the single boss SPI slot.

## Major optimizations already in this branch

```text
- Levels load from WOLF3D.PAK into SPI RAM.
- Music loads from WOLF3D.PAK into SPI RAM and streams through a 32-byte RAM buffer from the kernel pre-vsync callback.
- Boss, player, HUD weapon, and registered-only enemy sprite data can live in SPI RAM.
- HUD weapons use a Mode 23 page-blit mask/value format instead of per-pixel SPI drawing.
- Wall strips use page-level framebuffer commits instead of per-pixel writes.
- Some wall page commits use AVR inline assembly.
- A compile-time frame meter can show a 16-frame rolling average of update/render VSync cost.
- Door updates use a sorted moving-door list instead of scanning all doors every frame.
- Player/actor collision uses small cell-map bursts instead of scanning all active actors.
```

The old 22 KB wall lookup table is still disabled:

```c
#define WOLF3D_FAST_WALL_LUTS 0
```

## Building the default/shareware version

From the `default/` directory:

```bash
make clean
make
```

This builds the bundled/current raw-map set:

```text
Assets/RawMaps/rawmap*.dat
```

Default content settings:

```text
WOLF3D_MAPSET=shareware
WOLF3D_CONTENT_EFFECTIVE=shareware
WOLF3D_ENABLE_OFFICER=0
WOLF3D_ENABLE_MUTANT=0
WOLF3D_ENABLE_REGISTERED_BOSSES=0
WOLF3D_BOSS_SLOTS=1
```

Copy the generated `default/WOLF3D.PAK` to the SD card root.

## Building with full registered DOS maps

You need your own DOS Wolfenstein 3D map files:

```text
MAPHEAD.WL6
GAMEMAPS.WL6
```

Extract maps locally.  By default the Makefile looks in `Assets/RegisteredData/`, so you can copy the files there and run:

```bash
cd default
make extract-full-maps
```

You can still override the paths explicitly:

```bash
make extract-full-maps MAPHEAD=/path/to/MAPHEAD.WL6 GAMEMAPS=/path/to/GAMEMAPS.WL6
```

This writes extracted raw maps to:

```text
Assets/RawMapsFull/rawmap00.dat
Assets/RawMapsFull/rawmap01.dat
...
```

Then build the full mapset:

```bash
make clean
make WOLF3D_MAPSET=full
```

Aliases also work:

```bash
make WOLF3D_MAPSET=registered
make WOLF3D_MAPSET=wl6
```

The generated `WolfPakGenerated.h` records how many maps were packed, and the level-select/debug code uses that count.  The Makefile now enforces the expected count for the selected mapset:

```text
WOLF3D_MAPSET=shareware -> 10 levels from Assets/RawMaps
WOLF3D_MAPSET=full      -> 60 levels from Assets/RawMapsFull
```

Switching between shareware and full rebuilds `WOLF3D.PAK` and `WolfPakGenerated.h` through a small config stamp, so stale 10-level/full-level mismatches should fail early instead of producing a bad build.  Convenience targets are also available:

```bash
make pak-shareware
make pak-full
```

## Useful build switches

Print the active build configuration:

```bash
make print-config
make print-config WOLF3D_MAPSET=full
```

Common options:

```bash
make WOLF3D_MAPSET=shareware
make WOLF3D_MAPSET=full
make WOLF3D_SOUND=0
make WOLF3D_SPRITE_GRAY_STIPPLE=0
make WOLF3D_WALL_GRAY_STIPPLE=0
make WOLF3D_WALL_SIDE_STIPPLE=0
```

Registered-content feature flags:

```bash
make WOLF3D_ENABLE_OFFICER=1
make WOLF3D_ENABLE_MUTANT=1
make WOLF3D_ENABLE_REGISTERED_BOSSES=1
make WOLF3D_BOSS_SLOTS=7
```

Normally you should not need to set those manually; `WOLF3D_MAPSET=full` enables them through `WOLF3D_CONTENT=auto`.

## Adding registered-only enemy art

The default full build enables officer/mutant object conversion, but uses placeholder art unless you provide proper converted sprite headers.

By default:

```text
officer art -> guard placeholder sheet, stored in SPI RAM
mutant art  -> SS placeholder sheet, stored in SPI RAM
```

Override the sprite source at build time:

```bash
make WOLF3D_MAPSET=full \
  WOLF3D_OFFICER_HEADER=../DataHeaders/Data_Officer.h \
  WOLF3D_OFFICER_FRAME_ARRAY=Data_officerSprite_frames \
  WOLF3D_OFFICER_DATA_ARRAY=Data_officerSprite \
  WOLF3D_MUTANT_HEADER=../DataHeaders/Data_Mutant.h \
  WOLF3D_MUTANT_FRAME_ARRAY=Data_mutantSprite_frames \
  WOLF3D_MUTANT_DATA_ARRAY=Data_mutantSprite
```

The pixel arrays go into `WOLF3D.PAK`; the small frame tables are generated into `Data_RegisteredEnemyFrames.h` and compiled into flash.

This keeps shareware builds lean and avoids spending flash on registered-only enemy art.

## Adding more bosses

Boss sprite art is packed as PAK resources starting at `0x0300`.

A full build defaults to:

```text
WOLF3D_BOSS_SLOTS=7
```

The build system can pack multiple boss headers from a directory:

```bash
make WOLF3D_MAPSET=full \
  WOLF3D_BOSS_DIR=../Assets/BossHeaders \
  WOLF3D_BOSS_SLOTS=7
```

Expected files are C headers containing a `Data_bossSprite` byte array compatible with the current packed 2bpp sprite format.  Missing slots duplicate boss 0 so full map testing can proceed before all unique boss graphics are ready.

At runtime, only the needed boss slot is loaded into the single SPI boss sprite area.  E3M9 starts with slot 2, Hitler's mech suit.  When that form reaches the final mech death/transform frame, the actor remains alive, slot 3 is loaded into the same SPI boss sprite area, and the same actor restarts as the no-suit Hitler form.  The final points/kill credit are awarded only after the second form dies.

Boss HP is now selected per boss and difficulty.  Hans and Gretel are the only bosses that drop key 1.  Schabbs, Hitler, Otto, and General start a short boss-victory/death-cam placeholder timer after dying; when it expires the floor is marked complete.

Current boss AI is still simplified.  Chaingun bosses use the existing hitscan attack, while syringe/rocket bosses currently use stronger or weaker instant ranged approximations.  Proper visible projectile actors and an exact DOS-style death-cam replay remain future work.

## Original DOS source and data considerations

The original Wolfenstein 3D source release is useful for:

```text
- object ID mapping
- enemy class behavior
- boss behavior reference
- level progression rules
- scoring and item effects
```

The registered/full data files are separate and should remain user-supplied.  This repository should ship with only shareware/current-compatible data by default.

## Current limitations

```text
- Full registered maps can be extracted and packed, but officer/mutant/boss behavior is still simplified.
- Full 32×32 wall textures are not enabled yet.
- PATCH_STREAM reserves music patches 0..9 for wave instruments and 10..19 for percussion/noise from `MusicPatches.inc`; Wolf SFX start at `WOLF_PATCH_SFX_BASE=20` and are streamed from the SPI RAM SFX slot table when `WOLF3D_PATCH_STREAM=1` / `PATCH_STREAM=1` is enabled.
- Music streaming now prefers a guarded post-VSync refill callback registered with `SetUserPostVsyncCallback()` when the kernel provides it. If unavailable, `WolfMusic_serviceFrame()` falls back to normal VSync-safe user-code refill. Title/menu screens start `MENU_MUS` after the first menu draw, normal floor-complete screens start `ENDLEVEL_MUS`, and final/episode victory screens start `VICTORY_MUS` after their first draw so PAK-backed GUI bitmap loads can finish before playback begins. Level starts still use `Assets/Midi/MusicOrder.inc` for the current floor.
- Mainline SPI RAM reads/writes are guarded by the kernel `WaitVsyncSafe(work_cycles)` API when `WOLF3D_VSYNC_SAFE_SPI=1`, and `WolfSpi_*` now marks active user SPI transactions with volatile diagnostic IDs. VSync-side music refill and PATCH_STREAM reads first check that guard; if user SPI was interrupted, they skip/end safely instead of touching SPI RAM.
- `WOLF3D_FRAME_VSYNC_METER=1` overlays `VS:x.y` in the top-left corner. This is a 16-frame rolling average of VSyncs elapsed during update/render/present, before intentional frame pacing. Disable with `make WOLF3D_FRAME_VSYNC_METER=0`.
- `WOLF3D_FLIP_DIRECTIONAL_SPRITE_SIDES=1` swaps the side/corner directional actor frames to correct a left/right-facing mismatch seen on moving guards. Disable with `make WOLF3D_FLIP_DIRECTIONAL_SPRITE_SIDES=0` if another enemy set proves to use the old mapping.

- `WOLF3D_DAMAGE_DIRECTION_INDICATOR=1` draws a tiny edge marker during the damage flash. Actor hits call `Player_damageFrom()` so the marker is classified as front/back/left/right using the player-relative source position. Disable with `make WOLF3D_DAMAGE_DIRECTION_INDICATOR=0`.

- `WOLF3D_MUSIC_POSTVSYNC_STREAM=1` is the default. Music bytes are refilled from SPI RAM from a post-VSync callback when available; the callback skips refill if `WolfSpi_userTransactionOpen` shows VSync interrupted user SPI. `WOLF3D_MUSIC_PREVSYNC_STREAM=1` can still restore the older pre-VSync path for diagnostics, but do not enable both.
- `WOLF3D_MUSIC_FRAME_REFILL_BYTES=32` controls the maximum bytes copied from SPI RAM into `STREAM_MUSIC_RAM` per logic frame. The compressed songs are low bitrate, so a full 32-byte buffer should cover several slow render frames.
- `WOLF3D_SAFE_SFX_TRIGGER=1` waits for a VSync-safe window and briefly disables interrupts around `TriggerFx()` / channel-5 trigger setup. This protects PATCH_STREAM SFX initialization paths that synchronously read patch bytes outside the normal VSync `ProcessMusic()` block, without letting the callback call `WaitVsyncSafe()` from inside the kernel music tick. Disable with `make WOLF3D_SAFE_SFX_TRIGGER=0` only for diagnostics.
- `WOLF3D_SFX_PATCH_CACHE_ENABLE=1` keeps recently triggered SFX patch streams in rolling RAM cache windows. Defaults are `WOLF3D_SFX_PATCH_CACHE_COUNT=2`, `WOLF3D_SFX_PATCH_CACHE_BYTES=20`, and `WOLF3D_SFX_PATCH_CACHE_REFILL_MARGIN=6`. The cache is refilled from user code at the top of each logic frame; if a slow frame lets an SFX outrun its cache, the callback synthesizes a tiny `PC_WAVE,0`/`PATCH_END` tail instead of touching SPI RAM during kernel `ProcessMusic()`.
- Blocking PAK/SD reads now call `WolfMusic_stopAllPlayback()` instead of only stopping the song. This deliberately kills any still-playing PATCH_STREAM SFX before Petit FatFs takes the shared SPI bus; otherwise a VSync `ProcessMusic()` tick can advance an SFX patch stream while `pf_read()` is active.
- When the dedicated automap is visible, the health HUD is redrawn over the map at the normal lower-left HUD position so damage is visible without closing the map. Ammo remains hidden on the map screen.
- Link cable and UzeNet use deterministic input lockstep. A synchronized pause protocol and periodic state-checksum/resync system are not implemented yet.
- The combined network build must still be measured with AVR GCC; use `make network-link` or `make network-uzenet` if the both-transports ROM exceeds the ATmega644 flash or stack margin.
```

## Suggested next technical steps

```text
1. Measure the final AVR flash delta with the patched kernel and `WOLF3D_PATCH_STREAM=1`.
2. Use the reclaimed flash to test full 32×32 FX wall textures.
3. Add proper officer/mutant/player/boss art as SPI-backed PAK resources.
4. Add periodic network state checksums and a diagnostic desync screen.
5. Add synchronized pause/resume and match-abort control messages.
6. Use the public DOS source as a reference for simplified registered enemy/boss AI.
```


Blocking PAK SD reads additionally call `WolfMusic_stopAllPlayback()` immediately before `pf_lseek()` / `pf_read()`. `WaitVsyncSafe()` prevents starting too close to VSync, but it cannot guarantee SD latency. Stopping both the song streamer and active SFX prevents VSync `ProcessMusic()` from chasing PATCH_STREAM data while Petit FatFs owns the shared SPI bus. Gameplay restarts level music after the load completes.

## EEPROM save feasibility notes

EEPROM saves are realistic for small, explicit save records such as options, high scores, unlocked level/episode progress, or a restart-at-level snapshot.

A full save-anywhere snapshot is not realistic with the current SPI-RAM-heavy world model.  The mutable actor, item, door, cell-map, dirty-map, and streamed level state can occupy far more than AVR EEPROM should hold.  Prefer a compact record with magic/version/sequence/checksum and two rotating slots so a power loss during write does not destroy the previous save.

Good EEPROM payload fields:

```text
- selected difficulty
- current level/floor
- score, lives, health, ammo, keys, weapons
- high scores / best floor reached
- user options such as mute/debug toggles
```

Avoid writing EEPROM every frame or every pickup.  Write only from explicit menu actions, level transitions, game over, or high-score updates.  Use update-style EEPROM writes where possible so unchanged bytes are not rewritten.


### PATCH_STREAM synchronous trigger safety

`TriggerFx()`/`TriggerCommon()` may synchronously read a few PATCH_STREAM bytes when a sound starts.  Those calls happen from gameplay code, not only from the kernel VSync `ProcessMusic()` block.  The port waits for a VSync-safe window and briefly disables interrupts around SFX startup, while normal VSync music processing still uses raw SPI reads inside the kernel-owned audio window.

Renderer SPI transactions must also be short. HUD weapon blits and SPI sprite columns now copy the packed source bytes into small RAM buffers first, then release SPI RAM before doing CPU-heavy mask/merge or sprite-scaling work. This prevents an active SFX patch stream from colliding with a renderer-held sequential SPI transaction at the next VSync.

### Registered boss sprite slot plan

Full/registered builds now reserve 7 boss sprite resources so Hitler's two forms do not shift later episode boss IDs:

```text
0 Hans
1 Schabbs
2 Hitler mech suit
3 Hitler without suit
4 Otto
5 Gretel
6 General Fettgesicht
```

Boss HP/drop rules are implemented for the registered bosses.  Hitler's E3M9 mech-to-no-suit phase transition is implemented by swapping the loaded boss sprite slot from 2 to 3 at the final transform frame.  Schabbs/Otto/General have attack-kind placeholders, but visible syringe/rocket projectile actors are still future work.

## Full-build projectile test pass

Default builds now target the registered/full map set for testing:

```bash
cd default
make extract-full-maps
make WOLF3D.PAK
make clean
make
```

`WOLF3D_MAPSET=shareware` is still available when a 10-level build is desired.

This pass adds a small visible projectile system controlled by `WOLF3D_ENABLE_PROJECTILES`:

- Schabbs fires syringe projectiles.
- Otto fires rocket projectiles.
- General fires a rocket and also keeps his chaingun-style attack.
- Fake Hitlers are mapped as regular sub-boss enemies and throw slower magic-orb/flame projectiles.
- Player rocket launcher and flamethrower weapon types exist as a gameplay test path. Because pickup/HUD art is not final, default testing grants all weapons with `WOLF3D_START_CHEAT_ALL_WEAPONS=1`. Disable that for normal starts.

Projectile/explosion/flame art is currently placeholder flash sprite data in `DataHeaders/Data_Projectiles.h`. Final projectile, explosion, flame, and HUD weapon art can replace that later; the behavior is already routed through `Projectile.c`.

### Full-map wall ID conversion

Registered WL6 raw maps contain wall texture IDs beyond the reduced `Tile_Wall01..Tile_Wall22` runtime range. The PAK builder now folds unsupported original wall IDs back into the supported wall range before object IDs are generated. Without this, high original wall IDs can numerically collide with runtime door/actor/item tile IDs and corrupt later full-version levels.

### SRAM pressure defaults

The full registered test build is now tight enough that defaults bias toward boot safety:

- `WOLF3D_SEEN_WALL_SPI=1` stores the 128-byte automap seen-wall bitset in SPI RAM at Bank 0 `WOLF_SPI_SEEN_WALL_ADDR` instead of inside `Map`.
- `WOLF3D_SFX_PATCH_CACHE_COUNT=2` and `WOLF3D_SFX_PATCH_CACHE_BYTES=20` keep two very small rolling SFX patch windows in SRAM. This is intended to cover one normal SFX plus one enemy/channel-5 SFX without returning to the large full-stream cache.
- `WOLF3D_FRAME_VSYNC_METER=0` is the default; enable it explicitly when measuring.
- `WOLF3D_RENDER_QUEUE_CAPACITY=8` and `WOLF3D_MAX_PROJECTILES=4` are reduced from the earlier debug-heavy defaults.

Useful override examples:

```bash
make WOLF3D_FRAME_VSYNC_METER=1
make WOLF3D_SEEN_WALL_SPI=0
make WOLF3D_RENDER_QUEUE_CAPACITY=12 WOLF3D_MAX_PROJECTILES=8
```


### SFX patch cache rollback note

The default SFX patch cache is intentionally conservative again: one 32-byte rolling window.
This restores the last known booting configuration while keeping an aligned safe-end fallback
when a slow frame lets the cache run dry.  Increase `WOLF3D_SFX_PATCH_CACHE_COUNT` only after
confirming the build still has enough stack headroom on the target.

### Audio/SPI safety note

The default audio path is intentionally simple again:

- compressed song/event data is loaded to SPI RAM;
- music instrument/percussion patch command streams `0..19` remain in flash via `MusicPatches.inc`;
- Wolf SFX patch streams `20+` are read from SPI RAM by `PATCH_STREAM` only when no user SPI transaction was interrupted; otherwise the callback synthesizes a safe aligned end;
- user/game SPI access must use `WaitVsyncSafe()` through the `WolfSpi_*` wrappers;
- `TriggerFx()` / `TriggerCommon()` are wrapped with `WaitVsyncSafe()` plus a short interrupt-disabled setup window.

`WOLF3D_SFX_PATCH_CACHE_ENABLE` now defaults to `0`. With the cache disabled, VSync-side PATCH_STREAM SPI reads are guarded by `WolfSpi_userTransactionOpen`; with the cache enabled, cache misses still return an aligned safe end during `ProcessMusic()` instead of starting a VSync-time refill.
