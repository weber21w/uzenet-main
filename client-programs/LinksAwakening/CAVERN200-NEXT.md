# Cavern200 — native collision ownership, state effects, movement/map connection

Whole-game goal ACTIVE/unfinished. Previous199 goal turn was progress: sparse
player ownership and measured view optimization.200 now connects source player
geometry to those real sparse owners, executes six original effect routines
natively, and replaces the movement map replay with actual native geometry.
No playable200 game package or normal route advancement. Latest normal181/
checkpoint unchanged; CavernFrame still rejects unsupported active enemies9.

## Implemented native connection

cavern_player_collision.h supports OPTIONAL CAVEN_PCOL_CONTEXT_TYPE; every helper
receives caller context instead of a global CPU pointer. Default no-context198
API is preserved. Both variants compare all12528 original198 complete phase
outputs, all batch64KiB states and effect arguments/order exactly. That default
compatibility proof REPLAYS source effects; the sparse connection below does not.

cavern_player_collision_spi.h routes real state reads/writes through the sparse
bus, gates/latches missing facts/effects, and returns128 on any failed read even
if the geometry branch would otherwise return floor/early success. No full GB
RAM image, no new production CPU static or global context pointer. Failure is
fatal/partial, never rollback; earlier source-order writes remain. All later
writes/effects are blocked until a new lease opens.12 remaining collision effects
require the explicit OTHER owner macro and reject if unavailable.

Six REAL native original state effects:
-02:75F5 HurtBySpikes: nonzero DBC7 returns without writes; reset spin/charge/
 boots/running; negate BYTE vx/vy (128 stays128); airborne2; only TOP-DOWN sets
 vz16 and z+=2; ignore16, invincible48, subtract+=4 with byte wrap, wave3.
 Original comment says full heart, but actual code adds4 SOURCE units. Keep4.
-02:5420 writes noise4 only; no invented Moblin alert or audio side effect.
-00:0C7D fade48, noise6, disable movement/reset transition fields.
-00:0C83 fade48, preserve noise, disable/reset transition fields.
-00:0C89 indoor warp-category1 writes continue-music1/noise6 and PRESERVES fade
 timer. Otherwise executes the0C7D behavior. D401/DBA5 need real fact owners.
-00:0C9E disables movement by C11C3, clears C16B/C16C/D478; preserves fade/noise.
These queue actual source globals; native audio/fade/room-transition consumers
are NOT bound into gameplay yet. This is not permission for no-op consumers.

cavern_player_world_spi.h connects motion callback1 to actual native02:6C75 map/
collision.199 boundary flush/reload preserves actual writes outside the51-byte
view too. Remaining motion callbacks2draw/3runFX/4side/5ground/6splash still need
real implementations and reject when missing. No map result replay in this
joined path. Source geometry still uses the player-specific fine table; no
simplification of doors/ledge/switch/shield/dash/source byte-wrap behavior.

## State/ABI and assets

Source bus adds5 private globals C16B/C16C/D478/FFA8/FFBC by APPENDING to the old
81 offsets:86 private bytes +6 header =92B at F700..F75B,36B left in the qualified
128B F700..F77F reservation.131 globals now mapped total; all199 offsets and
coordinate adjustments unchanged. Header payload length changes81->86: old
player session must be explicitly reseeded from REAL entry state, never a
missing-header fallback/constructor health guess. Older frozen/executed199
programs and their header snapshots are untouched; never rebuild them.
CAVERN.DAT remains the versioned19935712B payload with17 real padding bytes and
room schema31524250, SHAc5e3eb25d4e808afe92f1c2210a67a01771528c004ffbbb9c494f116a972e4ef.
Source D800+ remains actual world status, never the stale object-snapshot tail.
Facts54 in diagnostics are EXPLICIT fixture values, not production room,
inventory, PPU or selected-file integration. Actor0 status is seeded for the
source side-room condition; other831 actor bytes are canaries in these tests.

Added immutable384B indexes for hot C1xx and FF80..FFFF source addresses:69+37
owned globals resolve without a binary search; descriptor source address still
verified, count131 compile-checked, unknowns still delegate/reject. Same canonical
storage, no mutable copies or CPU static. Actor/object routes unchanged.
Future source-map changes must regenerate the index header with its exporter.

## Source/AVR evidence and limits

20720 original cases:4096 complete basic effects,12528 point/background/map
cases,4096 joined original walk/air phases using native map. Original GB code
executes unmodified until the FIRST unsupported foreign handler, where reference
and native both stop with identical pre-effect state.16961 complete calls,3759
explicit required-owner rejections. Geometry/source cases are not filtered to
avoid unsupported features. The separate default/context compatibility run
compares all12528 COMPLETE original phases using source-effect replay. Do not
conflate those proof scopes.

Every sparse case compares131 source globals, all256 D700..D7FF padding/objects,
54 explicit facts, actor0status, result/rejection/error/lease bits, and all other
128KiB SPI bytes as canaries on host. Six effect op paths, all3 file tags, source
invincibility/side/recoil/overflow/fade cases covered. Original source197 walk/
air inputs include all256 object IDs. Missing fact cannot become successful
floor and blocks later writes/effects. All12 remaining effect dispatches reject.
Unknown motion draw/run/side/ground stop at original pre-effect state too.
Source1 basics+geometry passed; source2 adds joined walk/air; source3 additionally
exports all256 object bytes each native case; source4 uses indexed lookup. All
passed. Context source variants also passed. No executed program overwritten.

BOTH native revisions TERMINAL PASS exit0, all20720 cases/all480 output bytes
per case, complete final128KiB SPI exact, R1zero/SPstable, guard3615. Fixtures
store scripts/results on SPI0 and actual sparse canonical state/pool/objects on
SPI1. No native full GB-address mirror. Extra final rejection tests cover all12
foreign collision handlers, inactive context, invalid point8 and missing fact/
subsequent-access gating. The legitimate missing-fact pre-write private scratch
is snapshotted and restored after verifying later accesses cannot change it;
final whole-image check still detects unrelated/common-state corruption.

Frozen programs padded61952B, MUST NOT rebuild paths:
-effects-harness/LINK200.UZE SHA c63b7914d6d240b36b2513d29cde106d8dcb134cd34cfb1e379d51e55b56bf90,
 13294text/0data/225diagnosticstatic; binary search source bus.
-effects-harness2/LINK200.UZE SHA 6e418b35140d7d8be3896bc8000fab677d718d6a9532b93356eeded3fd9265e1,
 13720text/0data/225diagnosticstatic; hot source-index lookup.
Diagnostic text totals include fixtures/checks and are NOT net production growth.

Exact same10,608,640B input and9,945,600B gold in both frozen revisions.648 samples
(first case of each32-case batch) show aggregate24.0147% cycle reduction. Sampled
point27.818%, background29.730%, map31.980%, joined walk19.155%, basic27.543%.
575 samples faster;73 slightly slower. Air-only gains no lookup benefit and
costs22 extra clocks (~0.112%) from code generation/layout; do not claim every
phase improved. Indexed sampled ranges: basic556..5562, point6941..27370,
background1058..78519, map1100..85261, joinedwalk19418..119408,
air19280..20619. Includes diagnostic fact routing; NOT worst-case/full game/
IRQ/render/audio budget or physical timing proof. See source-index-comparison.

## Next actual work

Continue implementing remaining native FX/motion/ground/sword-static/draw/
terrain/pool/dialog/item/fact owners. Useful next targets from original code:
-00:0CC7 transient VFX: highest free slot; when FULL, decrement C5C0 and wrap
 FF->15, then REPLACE that occupied slot. It does NOT fail when full. Returns
 real C520+slot timer HL, writes type/timer15/X/Y. Proposed FC40..FC7F64B pool
 still needs real allocation/init/render/update/lifetime and cursor ownership.
-00:1756 runningFX tail-calls that pool; dust11/noise7/y+6 or splash12/jingle14.
-00:1794 ApplyLinkMotionState includes02:753A first, sword OAM and magic-rod
 projectile branches: not just a harmless render call.00:1828 invokes bank20
 pose49BA. Preserve source scratch/pose/attack effects while porting rendering.
Then bind real owner-entry/file/room/audio/transition state and full controller/
enemy/lifecycle/health/result frame order, verify native renderer and earn room17
fight/chest by normal controls. Respect liveFF99 versus C145 render snapshot and
close source leases while enemy/health caches own shared44.181 north still error9.
No replay handler may be substituted for an actual game effect.

Always ONE padded.UZE with all program/data concatenated via packrom dependency=.
No separate runtime SD files; raw200DAT/vectors are development intermediates.
Whole new-game-to-ending/later dungeons/save-reset-powerloss remain incomplete.
Physical SD/SPM/video/audio/controllers/EEPROM endurance and full frame/IRQ
budgets remain unverified; no hardware or whole-game completion claim.

200 evidence delta verified: original M14Test/default/evidence/cavern200-native-player-collision-delta-20261213/evidence.tar.gz, 9256251B, 2302members/60hardlinks, SHA95c0a2687bcaf04676fe2ca8c5ca56f7fa6844a090c613176b58594735bc3fe3; parent199 0e466f3a06ce15d195d871f5377b8d19a9c2aa68fa96b6a818ed80bff271a46c. All frozen diagnostics through200 and181/180 runtime/checkpoint reverified. Both native200 runs/context/source/index comparison/export tests terminal exit0. No playable200 game/whole-game/hardware completion claim.
