# Monster animation and level-ten redraws

The NES animation is independent of movement. In PRG bank 0, `$8129..$8152`
decrements `$0a`, reloads 10 at zero, and XORs the low bit of CHR bank `$0b`.
It also toggles `$0c` when that bank is below 14. Blocked enemies animate
because the PPU sees a different graphics bank, without another movement or
an additional NES drawing-queue entry.

The previous exporter retained only one CHR bank. The port also skipped
ordinary blocked-monster redraws once their initial image was present.

The exporter now includes the alternate packed CHR tiles in four obsolete
CHR-dump sectors at 101376. LoadWorld relocates these 2048 bytes to 127258,
after the hero pair table and before the HUD font at 130690. Pack length,
music addresses, SD asset count and 128 KiB compatibility remain unchanged.
Death/slime/dragon tiles baked from sprites retain their existing pixels.
All 101 canonical levels and their exit variants were regenerated.

The cosmetic clock advances once per simulated frame, initialized from the
captured NES countdown. A serviced blocked monster refreshes if its graphics
phase changed; moving monsters use that phase too. Visible attribute bit 2
retains the phase used to draw each tile. Palette descriptors consume only
bits 0..1. SpriteBackground reads the retained phase, so a player or projectile
overlapping a monster uses the same pixels as the panorama. Its raw tile cache
distinguishes phases. Low tile references bypass this extra attribute read.
Both cosmetic clock bytes participate in legacy UART snapshots.

This is still a presentation approximation: redraws follow actor servicing,
rather than changing every monster simultaneously at the NES bank-switch
instant. No actor limit, cooldown, pursuit, collision, contact damage or NES
queue admission was reduced. The cosmetic refresh adds no queue entry.

Level ten also refreshed six flashing floor plates together. Cosmetic plate
visits are now spread over sixteen updates and skip offscreen footprints.
Each plate retains a 32-update blink period with a slot-dependent offset.
It catches up on a scheduled visit after entering the descriptor window.
This blink was already a port-only cosmetic effect. Collision/trigger state
does not depend on it. Mode 2 object replacement always updates the backing
world, including offscreen objects.

Moving the player also used to invalidate the HUD cache. The obsolete
LevelPlayer marker calls are removed: drawing compares actual health,
inventory and treasure values, and transitions still invalidate the cache.
Stamp advances a local bit mask instead of calling GameBit in its tile loop.

## Validation of the animation pass

Animation-pass normal BL5 build: 61260/61440 flash, 3881/4096 static SRAM, 215 bytes
reserved for stack. The single-file UZE remains 38704128 bytes with 114 assets.
SHA-256: `6394501bf87cd044bb64e5105547f4ef388def7fdefb6f2dad34457f9d88665c`.

- `tools/check_monster_animation.py`: 65536 cases executing the original 6502
  clock instructions; 80 real AVR blocked-actor cases across five families,
  eight facings and both phases; 28 sprite-background phase/cache cases.
  Checks unchanged blocked positions/directions, tile/palette/panorama
  pixels, relocated SPI data and AVR return ABI.
- `tools/check_level10_render.py`: 300 walking updates each for one and two
  local players. Single player had zero missed display frames. Two players
  improved from 21 missed frames to 1. That remaining overrun is unresolved;
  the raster ownership guard remains enabled. Cycle measurements include
  interrupt time, including the blank raster on missed frames.
- `tools/check_sprite_equivalence.py build/monster-animation/before`: 16
  before/after sprite/HUD comparisons, both player counts and all fine
  offsets. Pixels and packed descriptors match; stack guards 139/137 bytes.
- `tools/check_restore_part_emulator.py`: 208 before/after floor-restoration
  cases, all masks and seam/bottom positions; maps, pixels and descriptors
  match. 192 interrupt-free timing cases save 90..207 cycles against that
  test's archived C-restoration baseline.
- `tools/check_bl5.py`: single-file title/gameplay, palette, pause load and
  restoration, routes, attract demo, late level 99 and missing-BL5 message.
- All 114 bundled assets match the source assets. 354 canonical/exit-variant
  packs were audited for unchanged baked Death/slime/dragon art.

Reports and the pre-change firmware are under `build/monster-animation/`;
sprite and restoration reports retain their existing tool output paths.
All emulator runs reuse `default/cuzebox.exe`. No full TAS replay or hardware
timing certification was performed for this presentation change.

## Follow-up: remove the remaining measured level-ten overrun

Normal builds now commit the cached NES state once, after both projectile
passes. HealthTick's earlier commit wrote the same 176 cached bytes before
projectile processing, whose consumers use the authoritative cache. Native
records/kinds and changed object links/coordinates already write through.
This removes about 3,800 foreground cycles per update. TAS_COMPAT builds keep
the earlier commit so the existing health/NMI replay checkpoint remains
visible in the SPI mirror. This changes storage timing, not gameplay rules.

PlayerSpritesDraw also uses a new AVR PlayerRenderSwap instead of exchanging
the full gameplay context to draw P2. It swaps pixel X/Y, health, pose,
invulnerability and exit state: nine bytes across six fields. It preserves
camera, inventory, movement and other gameplay fields. C assertions guard
the other-player offsets. Gameplay keeps the existing full PlayerSwap.
Measured two-player sprite drawing saves 972..1,263 cycles across the eight
fine-offset cases, averaging 1,149.5 cycles. No raster code or ownership guard
was changed.

The final build uses 61,328/61,440 flash bytes, 3,881 static SRAM bytes and
the same 215-byte stack reserve. This pass adds 68 flash bytes and no SRAM.
The UZE remains 38,704,128 bytes with the same 114 assets. SHA-256:
`68d4963b42016982f790295dfdac89be56e0b3f9b90cfe9b9544c84469bb26f8`.

- Level-ten walking, 300 updates each: zero missed frames in single player
  and two players. The previous build recorded one in the two-player run.
- Two-player walking/shooting, 300 updates: zero missed frames.
- Cache-commit comparison: 600 old/new updates match for all 52 serialized
  gameplay fields, native actor records, NES RAM and the projectile/state
  region. Twelve complete 128 KiB SPI RAM snapshots match as well.
- Renderer comparison: all 16 sprite/HUD pixel and packed-descriptor cases
  match the previous build; stack guards remain 137 bytes in that fixture.
- `tools/check_player_render_swap.py`: 65,536 AVR cases check all selected
  fields, preservation of unrelated fields, and exact double-swap restoration.
- An isolated TAS_COMPAT=1/PASSWORDS=1 object compilation verifies that the
  HealthTick checkpoint flush remains; the normal object omits it.
- All 114 bundled assets still verify against their sources.

Reports and the previous firmware are in `build/render-overrun/`. Timing
and state traces are in `build/monster-animation/render-swap-*` and
`build/monster-animation/flush-*`. These focused tests do not certify every
crowded scene or replace the retained full TAS replay.

This local build has not replaced the published uzenet.us development build 1.
