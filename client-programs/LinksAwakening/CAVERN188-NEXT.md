# Cavern188: real room asset/render/menu integration

Whole-game goal ACTIVE/unfinished.187 was progress (lifecycle and source OAM
job verification).188 wires matching art, native Draw routing, actual SD load
and menu restoration into the room program, and verifies its real compositor
and IRQ scanout. This is NOT a normal northern-room fight or new release.
Worktree `/home/datastream/dev/uzebox-master/demos/M14Test-kiki-bridge-work`.
ONE padded `.UZE`, every program/data payload via packrom `dependency=`.

## Playable baseline and executable precautions

Still `default/cavern181/LINKAWAK.UZE`,22766943 bytes, SHA256
`0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5`.
Earned `default/cavern181/native-game1/checkpoints/Link_s_Awakening_DX/slot_5.czs`,
SHA256 `f6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8`.
Both unchanged.181/180 frozen runtime/source trees were rehashed after edits.
Unknown actors STILL fail error9 in CavernFrame:187 lifecycle is not yet
connected to the real owner. Do not enter north in181. No188 playable bundle.

NEVER rebuild executed diagnostics through187 or any of188/render-lab,
render-lab2,render-lab3. The ordinary188/cavern build is an UNEXECUTED link
probe; it is not a playable freeze. Use a new version for subsequent execution.

## Production changes

- `combat.c` includes matching187 enemy-assets, loads CAVENEMY.DAT prefix for
  interior242/context17, and routes normalized graphics128..204 to its chip1
  atlas. The C draw emitter supplies external IDs160..236 before normalization;
  they do NOT select the remote-player path. Room18 pot route remains separate.
- `cavern_enemy_assets_native.h`: fresh entry loads private4087 bytes at chip0
  12408..16494 and atlas11550 at chip1 A000..CD1D, clears the shared64-byte
  job region FC00..FC3F. File size checked. All SD reads happen with scanout
  disabled; successful calls restore its previous enable state, failures leave
  it disabled with sprite cache invalidated. No static CPU RAM added.
- `cavern_native.h` invokes the enemy asset load alongside its existing pot
  load. `opening.h` calls native enemy queued drawing. No enemy suppression or
  fake clear/key/grant was added; the unsupported actor error remains explicit.
- `inventory_native.h` closes inventory by restoring ONLY the enemy atlas
  before room background/HUD/render. Actor pool, jobs, object/meta pages and
  private combat/pose tables survive. Other owners compile this hook out.

Ordinary link probe:48684 text+188 data =48872 flash;3752 static CPU RAM,
same static RAM as180. This excludes the pending actor/hero/drop/bomb/FX glue.
Build command/logs retained under188/logs; generated network/options/world
headers were held unchanged (`make -o`) and no older target was rebuilt.
One initial compile error (missing early extern world_room) was corrected.

## Asset preservation and real native verification

`asset-restore-host.json`: actual header AND actual TransferFile body run
against real37296-byte187 data with modeled file/SPI APIs.32 fresh loads,
32 inventory-overwrite/restores,5 inactive-room no-ops and7 failure modes.
Full128KiB SPI images prove only intended ranges changed. Bounded512 reads
while scrolling; scanout disabled during I/O. This is a HOST check.

Three isolated whole-room fixtures use production main's boot/filesystem,
loaders, compositor, inventory open/close, SD and real IRQ code. Synthetic
jobs and invincible-flash-hidden hero isolate sprite art; NO actor updates,
normal controls/route, death/drop state changes or SPM handoffs are performed.
All source constructors remain live and byte-identical during these fixtures.
The root is the lab program; inherited31-image game payload is retained only
as fixture assets. These ROMs are not release/download replacements for181.

Every fixture is ONE padded22843824-byte dependency UZE,118 entries,
CAVENEMY.DAT appended inside it. All prior117 payloads and offsets unchanged.

- render-lab:SHA `d08a5287feee89679a15a1e8faf10197834802083ac3c6e7ebb71d5d58d5f442`.
  Native-render1 and2 fail the first render deadline. Initial telemetry was0;
  first render missed1. Cause: fixture drew at an arbitrary video phase after
  setup/SD service rather than waiting like the normal main loop. Retained.
- render-lab2:SHA `16f903f9c7f3a98dd5e9e5b22fd5235902b08037bf8086d8d34c06a8ca2219a9`.
  Adds WaitVsync before operations, matching main-loop synchronization; no
  production timing code changed to hide the failed fixture. Native-render3
  PASS221 cases at24,24/72,56/120,88, every55 rows/all77 frames, active shadows,
 55 actual inventory-close restores and one overlapping4-job priority case.
- render-lab3:SHA `d65415a660e449d0ded043fdf37533a17fed3c4891e4ab747a2ab03de6da3136`.
  Native-render4 PASS221 cases at0,0/73,59/148,119: top/left clipping, unaligned
  spans and right/bottom clipping, same menu/shadow/priority coverage.

Combined442 native frames:9052160 original BG+OAM pixels match the actual
native framebuffer;737280 pixels additionally match actual IRQ screenshots.
110 real menu restores preserve private tables/atlas,832 actor bytes+64meta,
256objects,hero and104 durable fact bytes. No missed frames/audio underruns
from the initialized boundary in either passing run; FLASH/frozen hashes exact.
Both fixtures retain SRAM guard88. This is a tight fixture guard, NOT proof
that integrated combat fits its stack/field deadline. No new CPU state was
reserved by the asset/render/menu binding.

`menu-canvas-equality.json`:16 saved before/after menu screenshot pairs are
identical across the ENTIRE640x280 native canvas (2867200 compared RGB pixels),
including HUD. This is before/after equality, not an independent whole-HUD
source oracle. Flash-after-menu screenshot was visually inspected.
All own build/source/emulator jobs terminal0. Logs/failures/screenshots retained.

## Next integration

The real room now has its assets, draw route and menu restoration. Connect
187 lifecycle into the descending shared16-slot scheduler, source hero
timing/health/physical response, pool death/drop/history and pickup, marked
bomb2/explosion/terrain and other-actor interaction, transient effects, and
chest61. Do not omit these to produce a superficially playable fight.
Source health uses8 units/heart; retain fractional damage. The old native
attack14/three-phase animation has NOT been qualified as source sword timing.
Combat shared state must persist without consuming the remaining menu stack.
Potential SPI gap after inventory DE94 and before UI state DFC0 needs a full
writer/ownership audit BEFORE allocation; nothing was allocated there188.

Shared OAM24-slot allocation/wrap/scanline budget still needs integration;
the4-job priority fixture does not prove crowded-frame behavior. Real scroll
between room18/17, carried objects across that boundary, general transition
prepass/gates, BG priority in other rooms, normal hero/source combat timing,
all combined effects and full-frame CPU/RAM budget remain unverified.
Event61 chest content1A grants at source OPENING time, with correct stored and
current flags and presentation. Keep every source roster slot/actor/fact.
Then freeze a fresh GAME image, package ONE dependency UZE, and continue via
normal controller fight/chest from the earned181 checkpoint.

Full game, later dungeons, newgame-to-ending, save/reset/power-loss remain
unfinished. Physical SD/SPM timing, video/audio/controllers, EEPROM/endurance
and long sessions remain unverified. Goal not complete.

ARCHIVE188 VERIFIED:2437 members/230 exact duplicate hardlinks/10104150B SHA71121c48de8153567799b3c2daa7a74a4cda81ddc3e1e23a320027ba52664926; original default/evidence/cavern188-native-assets-render-menu-delta-20261213/evidence.tar.gz. Every member read back;187 parent chain required/rehashed;181/180 runtime/source and all frozen diagnostics through188 reverified. All own handles terminal0. Whole-game goal ACTIVE/unfinished.
