Wolfenduino Uzebox SPI-RAM / WOLF3D.PAK branch
================================================

Runtime layout
--------------
- WOLF3D.PAK is the only SD resource file the game opens.
- Copy default/WOLF3D.PAK to the SD card root.
- Levels are loaded one at a time from WOLF3D.PAK into SPI RAM bank 0, 0x0000-0x3fff.
- Music is loaded from WOLF3D.PAK into SPI RAM and streamed through the 32-byte STREAM_MUSIC_RAM ring buffer from a kernel pre-vsync callback.
- Music refill now prefers a guarded post-VSync callback when the kernel provides it; otherwise it falls back to top-of-frame user-code refill. The old pre-VSync stream path is diagnostic-only.
- Mainline SPI RAM helpers call the kernel WaitVsyncSafe(work_cycles) guard before starting a bounded SPI RAM transaction.
- Main-menu/help/win/floor-complete backgrounds are copied from WOLF3D.PAK into SPI RAM bank 1, then blitted from SPI RAM into the screen buffer.
- Gameplay sprites and wall textures remain in flash for renderer speed.

Map build source of truth
-------------------------
The map source is now Assets/RawMaps/, not Assets/PakSource/maps.bin.

Each raw map file is 8192 bytes:

	bytes 0x0000-0x0fff: 64x64 Wolf3D wall/tile plane
	bytes 0x1000-0x1fff: 64x64 Wolf3D object plane

The Makefile packs every file matching these patterns, sorted naturally:

	Assets/RawMaps/rawmap*.dat
	Assets/RawMaps/rawmap*.raw
	Assets/RawMaps/*.raw

So these names work as expected:

	rawmap0.dat
	rawmap1.dat
	rawmap2.dat
	...
	rawmap10.dat

The packer converts raw maps into the existing 16 KB runtime level layout:

	0x0000-0x1fff: horizontal 64x64 tile/id pairs
	0x2000-0x3fff: vertical   64x64 tile/id pairs

This is the same layout the SPI RAM map reader already uses.

Building WOLF3D.PAK
-------------------
From default/:

	make WOLF3D.PAK

or directly:

	python3 ../Tools/make_wolfpak.py \
		--raw-maps-dir ../Assets/RawMaps \
		--gui-dir ../Assets/PakSource \
		--music-inc ../DataHeaders/music-compressed.inc \
		--tile-header ../Game/TileTypes.h \
		--generated-header ../DataHeaders/WolfPakGenerated.h \
		--out WOLF3D.PAK

The packer also writes:

	DataHeaders/WolfPakGenerated.h

That header contains the level count. The game uses it for level loading and menu progression.

Replacing or adding levels
--------------------------
To replace a level, overwrite the corresponding raw map:

	Assets/RawMaps/rawmap3.dat

To add levels, add more raw maps:

	Assets/RawMaps/rawmap10.dat
	Assets/RawMaps/rawmap11.dat
	...

Then rebuild:

	cd default
	make clean
	make

Level progression currently assumes Wolf3D-style episodes of 10 maps:

	slot 0-7: normal floors
	slot 8:   episode final floor
	slot 9:   secret floor

So 30 maps are treated as 3 episodes:

	0-9, 10-19, 20-29

Secret exits jump to slot 9 within the same episode, and completing a secret floor returns to slot 1 within that episode.

Extracting original Wolf3D maps
-------------------------------
A helper is included:

	Tools/extract_wolf3d_maps.py

Use it with game data you are legally allowed to use. Example:

	python3 Tools/extract_wolf3d_maps.py \
		--maphead /path/to/MAPHEAD.WL6 \
		--gamemaps /path/to/GAMEMAPS.WL6 \
		--out-dir Assets/RawMaps \
		--first 0 \
		--count 30

That writes:

	Assets/RawMaps/rawmap00.dat
	Assets/RawMaps/rawmap01.dat
	...

Then run:

	cd default
	make clean
	make

Notes on original maps
----------------------
- The extractor decodes Carmack + RLEW compressed Wolf3D map planes.
- The output raw map format matches the FX raw maps: wall plane plus object plane.
- make_wolfpak.py converts original Wolf3D tile/object IDs into this port's TileTypes.h enum.
- Some original Wolf3D objects that this port does not yet have graphics/behavior for are intentionally ignored during conversion.
- Original 30+ map sets will likely reveal missing wall textures, object sprites, or episode/end-of-game behavior. The map pipeline now supports them; renderer/content parity is the follow-up work.

PAK format
----------
Header, little-endian:

	u32 magic      "W3PK"
	u16 version    1
	u16 entryCount
	u32 dirOffset
	u32 dataOffset

Directory entry, 16 bytes:

	u16 id
	u8  type
	u8  flags
	u32 offset
	u32 packedLen
	u32 unpackedLen

Resource IDs:

	0x0000 + N   level N
	0x0100 + N   compressed music stream N
	0x0200       title background
	0x0201       help background
	0x0202       win background
	0x0203       floor background fallback
	0x0204       floor background 1
	0x0205       floor background 2
	0x0210       UI blob

Cold UI offload:
	0x0211 Data_Faces.bin, difficulty/game-over faces drawn from SPI RAM.

Boss sprite offload
-------------------
Boss sprite pixel data is now packed into WOLF3D.PAK as resource 0x0300 and copied to SPI RAM bank 1 at WOLF_SPI_BOSS_SPRITE_ADDR during Engine_init().

Only the small boss SpriteFrame table remains in flash. This keeps normal enemies/items/decorations in fast flash while moving the low-concurrency boss pixel payload out of program memory. Future episode bosses can use resource IDs 0x0301, 0x0302, etc. and reuse the same SPI RAM slot.

Debug level select
------------------
This branch enables WOLF3D_DEBUG_LEVEL_SELECT by default. The main menu and
pause menu include LEVEL SELECT. Controls on that screen:

	LEFT/RIGHT: change level by 1
	UP/DOWN: change level by 10
	A or START: load selected level
	B: return to previous menu

The selected level is loaded through the same WOLF3D.PAK -> SPI RAM path as
normal progression, so it is useful for testing newly imported raw maps.

2026-05-05 two-player/boss-slot notes
-------------------------------------
- WOLF3D_LOCAL_TWO_PLAYER defaults to 1 for local two-player simulation scaffolding.
- Player 1 uses joypad 0. Player 2 uses joypad 1.
- The game still renders player 1's view only. Player 2 is drawn as one SPI-backed world sprite when visible.
- Actor simulation now activates around the union of both players and enemies target the nearest live player with clear line of sight.
- Boss sprite pixels are loaded by level/episode from WOLF3D.PAK resources 0x0300 and up.
- make_wolfpak.py emits six boss slots by default. Until new boss art is added, missing slots duplicate boss 0.
- The temporary multiplayer player sprite is packed as WOLF3D.PAK resource 0x0310 and loaded into SPI RAM at level start.

2026-05-05 player-2 startup fix
--------------------------------
- Player 2 now starts dormant. Joypad-1 input activates player 2.
- Dormant player 2 is not rendered, does not open doors, does not activate enemies, and is not considered a damage/collision target.
- Player 2 is placed in a nearby empty cell that prefers not to touch doors, so activating two-player mode should not start with the second player standing in a doorway.

HUD weapon sprites
------------------
HUD weapon pixel data is now packed into WOLF3D.PAK and loaded into SPI RAM at level start.
The weapon frame tables remain in flash because they are tiny; only the large packed pixel arrays moved out.
Resource IDs:
  0x0320 pistol
  0x0321 knife
  0x0322 machine gun
  0x0323 chain gun
  0x0324 rocket launcher
  0x0325 flamethrower
SPI RAM slots:
  0x7800 rocket launcher, 768 bytes
  0x7b00 flamethrower, 768 bytes
  0x7e00 knife, 512 bytes
  0x8000 pistol, 768 bytes
  0x8300 machine gun, 768 bytes
  0x8600 chain gun, 2048 bytes

The knife and pistol slots are intentionally swapped relative to the older layout. Everything above the old 0x7800 weapon start was shifted up to make room for the two new 768-byte advanced-weapon HUD slots. Until final rocket/flame HUD art exists, the packer aliases both new resources to machine-gun placeholder art so the reserved slots are exercised without overflowing them.
The current draw path is a C SPI-backed blitter. A later AVR asm blitter can replace Renderer_drawWeapon() to overlap SPI reads with decode/write work.


SPI PATCH_STREAM AUDIO
----------------------
The packer exports only the Wolf SFX patch command streams into WOLF3D.PAK resource 0x0340. Each SFX slot is fixed at 256 bytes for easy addressing: (patch - WOLF_PATCH_SFX_BASE) * 256 + byteOffset. Commands are normalized to 3 bytes: wait, command, param. PATCH_END is stored as 0, 0xff, 0.

Music patch numbers 0..9 are wave instruments and 10..19 are percussion/noise instruments from MusicPatches.inc. Those are served directly by the PATCH_STREAM callback. Wolf SFX begin at WOLF_PATCH_SFX_BASE=20 and are read from the SPI RAM SFX slot table, including the channel-5 PCM duplicate entries.

At boot Engine_init() loads this resource into SPI RAM bank 1 at WOLF_SPI_SFX_PATCH_ADDR. With WOLF3D_PATCH_STREAM=1, the Makefile passes PATCH_STREAM=1 to the kernel, Platform_init() calls InitMusicPlayer() with no flash patch table, and WolfSfxStream.c provides the required UserPatchStreamGetType(), UserPatchStreamGetPcmOffset(), UserPatchStreamGetLoopStart(), UserPatchStreamGetLoopEnd(), and UserPatchStreamReadByte() callbacks.

By default, music streaming is now refilled from a guarded post-VSync callback when the kernel provides SetUserPostVsyncCallback(). If that hook is absent, WolfMusic_serviceFrame() falls back to normal VSync-safe user SPI refill at the top of each logic frame. Post/pre-VSync refill paths check WolfSpi_userTransactionOpen before touching SPI RAM; if VSync interrupted a user SPI transaction, the refill is skipped and WolfSpi_vsyncBlocked* records the reason. The old pre-VSync refill path can be restored for diagnostics with WOLF3D_MUSIC_PREVSYNC_STREAM=1, but do not enable it together with WOLF3D_MUSIC_POSTVSYNC_STREAM=1.

The legacy WolfSfxPatchStreamCallback(patch, offset, outCommand) helper remains for debugging and reads three bytes from the same SPI slot.

Network determinism note
------------------------
Player slots are canonical simulation slots, not local/remote identity slots.
For link-cable and UzeNet lockstep, both machines store player 1 in the same
canonical slot and player 2 in the same canonical slot. A client controlled by
player 2 renders from canonical player 2 rather than changing simulation order.
Actor activation uses the union of canonical player activation regions, and
bounded active lists keep the lowest sorted object IDs when overflowing so the
result is independent of scan order. See NETWORK_INTEGRATION.md.

Moving doors are kept in a sorted dense active-door list.  Idle doors remain in
SPI RAM and are found through the door cell map.  Only moving doors update each
frame, which avoids scanning the full door table while preserving deterministic
update order.

Registered/full DOS map sets
----------------------------
The Makefile can now build either the bundled current/shareware-style raw map set
or a registered/full map set extracted from your own DOS files.

Default/current build:

	cd default
	make clean
	make

Full registered WL6 extraction using the default Assets/RegisteredData paths:

	cd default
	make extract-full-maps
	make clean
	make WOLF3D_MAPSET=full

Explicit MAPHEAD/GAMEMAPS overrides still work:

	make extract-full-maps MAPHEAD=/path/to/MAPHEAD.WL6 GAMEMAPS=/path/to/GAMEMAPS.WL6

Aliases accepted for the full set:

	WOLF3D_MAPSET=full
	WOLF3D_MAPSET=registered
	WOLF3D_MAPSET=wl6

Audio build options:

	WOLF3D_PATCH_STREAM=1           default; use kernel PATCH_STREAM callbacks and SPI RAM patch command data
	WOLF3D_PATCH_STREAM=0           fallback; use the old flash PatchStruct table

Build feature tier:

	WOLF3D_CONTENT=auto       default; shareware maps stay lean, full maps enable registered features
	WOLF3D_CONTENT=shareware  force lean shareware feature set
	WOLF3D_CONTENT=full       force registered feature switches on

Current registered-only feature switches:

	WOLF3D_ENABLE_OFFICER=0/1
	WOLF3D_ENABLE_MUTANT=0/1
	WOLF3D_ENABLE_REGISTERED_BOSSES=0/1
	WOLF3D_BOSS_SLOTS=1..6

The default/current shareware build uses:

	WOLF3D_ENABLE_OFFICER=0
	WOLF3D_ENABLE_MUTANT=0
	WOLF3D_ENABLE_REGISTERED_BOSSES=0
	WOLF3D_BOSS_SLOTS=1

The full/registered map build defaults those switches on and reserves six boss
slots in the PAK.  Run this to see the effective settings:

	cd default
	make print-config
	make print-config WOLF3D_MAPSET=full

The extractor preset wl6-full exports up to 60 maps by default. If you only want
a subset, run Tools/extract_wolf3d_maps.py directly with --first and --count.

The generated DataHeaders/WolfPakGenerated.h records the actual level count in
WOLF3D_PAK_LEVEL_COUNT, so level select and progression follow the packed PAK.

Full-map content caveats:
- The map pipeline can carry all original map geometry/object IDs into the PAK,
  but unsupported actor/object types still need gameplay/sprite support.
- Officer and mutant map objects are now feature-gated.  When enabled, they use
  temporary placeholder behavior/art so full-map testing can proceed before the
  real officer/mutant sprites and AI are imported.
- Registered boss object IDs can be routed to the generic boss actor for now.
  Unique episode bosses should later use separate PAK boss resources and actor
  type/AI differences.
- Object/wall variants beyond the current Uzebox set may still need additional
  TileTypes, sprites, AI, and conversion mappings.
- Personal extraction from your own copy is fine for development. Do not share
  registered/commercial map data or derived PAKs unless you have the rights.


VSync-safe SPI RAM transactions
--------------------------------

This build assumes the kernel provides:

	bool IsVsyncSafe(u16 work_cycles);
	void WaitVsyncSafe(u16 work_cycles);

When WOLF3D_VSYNC_SAFE_SPI=1, mainline WolfSpi_read(), WolfSpi_write(), and
WolfSpi_seqReadStart() call WaitVsyncSafe(work_cycles) before taking SPI RAM.
The work value is a conservative cycle estimate for the whole bounded
transaction. If the next vsync audio/PATCH_STREAM block is too close, the
kernel waits until the transaction can start safely.

The pre-vsync music callback deliberately uses raw sequential SPI RAM access:
it already runs immediately before ProcessMusic(), fills STREAM_MUSIC_RAM, and
releases SPI RAM before ProcessMusic() can trigger PATCH_STREAM reads. Likewise,
PATCH_STREAM byte callbacks use raw one-byte SPI RAM reads because they are
called from inside ProcessMusic(), not from mainline code.

WolfPak SD reads are also preceded by WaitVsyncSafe() because SD and SPI RAM
share the SPI bus. This reduces the chance that automatic vsync audio processing
interrupts a PAK load while the SD card is selected.

This is intended to avoid PATCH_STREAM callbacks firing during a mainline SPI
RAM or SD transaction. No patch command cache is used.

Long SD card operations are still a separate concern because SD latency is not
as tightly bounded as SPI RAM. Keep SD reads chunked and avoid leaving an SD
transaction selected across the audio tick.


Blocking PAK SD reads additionally call `WolfMusic_stopAllPlayback()` immediately before `pf_lseek()` / `pf_read()`. `WaitVsyncSafe()` prevents starting too close to VSync, but it cannot guarantee SD latency. Stopping both the song streamer and active SFX prevents VSync `ProcessMusic()` from chasing PATCH_STREAM data while Petit FatFs owns the shared SPI bus. Gameplay restarts level music after the load completes.
