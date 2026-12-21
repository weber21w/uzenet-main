# Cavern198 — player collision, background probes, room boundaries

Whole-game goal ACTIVE/unfinished. Previous goal turn was progress: safe cleanup
consolidated identical historical files without losing their bytes or paths.
This turn implements original player geometry and transition configuration;
latest normal playable181/checkpoint unchanged. No playable198 game package.
Actual CavernFrame remains pot/inactive-warp-only/error9 for other active types.

## Implemented logic

cavern_player_collision.h implements original02:6F2C..7467 collision probes,
7468 fine-door special behavior,74AD dash recoil,6E45 background collision and
6C75 boundary/transition setup. Eight physical probes; wrapped D7 object lookup;
all three source physics groups; byte-wrap/counters; player-specific fine table.
The enemy fine-collision table is different and must not be reused for Link.
904 ROM-verified PROGMEM bytes in cavern_player_collision_tables.h.
No production CPU static RAM allocation or full GB-address mirror is authorized.

Floor/solid/stairs/narrow doors/ledges/switch blocks/keyholes/locked doors,
shutters/boss doors/fine geometry/ghost-Marin gates/dialog requests/push counts/
tombstone gates/dash-breaking requests preserve source branch and effect order.
Full-pool keyholes intentionally retain original unchecked slotFF alias writes
(C3BF orC53F). Dash rocks reveal before allocation; failed allocation keeps the
collision and does not fabricate debris/noise. Existing DB flags, pool slots,
object layout, room status and inventories need their real canonical owners.

Vertical background probes and slide precede horizontal probes/slide. Waterfall
fall differs from the ledge helper: it does not align X first. Source signed-byte
negation happens before arithmetic quarter-speed dash recoil, including128.
Source shake axis uses ONE SLA: (direction&2)<<1. Boundary configuration sets
C124/C125 and related source fields but does not perform the later room load.
Raw roomFFF6, layoutDBAE and native room index are distinct. Side-background
6B66 remains a mandatory effect rather than an invented native substitute.

Every effect requires a real owner. ReturnFFFF means missing/failed effect;
collision returns128 and stops later callbacks. This can leave source-order
partial writes: no rollback or safe fallback is promised. Invalid probe8 rejects
before mutation.18 effect addresses:75F5,2385,2373,237C,0C7D,0C83,0C89,0C9E,
2178,3B86,0CC7,53B0,09C8,27F2,2802,5420,1828,6B66. Spawn returns original DE
slot/FF; transient VFX returns original HL timer address; remaining returns are
ignored unlessFFFF. Terrain reveal uses cell parameter; push helper threshold
uses parameter. No missing-owner no-ops may be bound in production.

## Source evidence

12528 untouched original source phases:8416 point,2064 background,2048 map.
Includes240 targeted cases:120 keyholes including full pools;56 tombstone
scenes;48 dash rocks with full/free pool;16 full-wall dash scenes including
negative128 speeds. All256 object IDs,3 physics tables and8 probe points are
covered. Every one of18 effect paths is exercised, including40 tombstone calls.
All nonstack source8000..DEFF/FE00..FFFF memory and banked VRAM/WRAM compare.
Full original effects execute on both original and host sides using separate
source executors. This is NOT proof of native effect/side/pool/terrain bindings.
Missing-owner contract replays12528 cases and explicitly rejects each of18
first-seen effect paths without running later callbacks. Invalid point8 leaves
RAM unchanged. See collision-source.json and collision-contract.json.

Retained failures: source1 case1614 exposed missing X alignment for a ledge;
source3 case8232 exposed an extra dash shake shift. Both core errors fixed,
then full source comparison rerun. Source5 stopped because its fixture loop
shadowed the target dictionary with an AssetGB instance; fixed test only.
Source6 all12528 pass; source7 repeats them and exports compact native vectors.
Logs retained under default/cavern198/logs. Failures are not gameplay evidence.

## AVR diagnostic scope

Frozen collision-harness/LINK198.UZE padded61952B SHA
`ef7631a015424006d4ec9da97ac06ffe74975dbb4056849150a887151f7c9bd1`.
7494 text/0data/17 diagnostic static bytes. Freeze/source hashes predate first
execution. Never rebuild this or any other frozen/executed harness path.

SPI0 holds a full64KiB GB-address fixture ONLY in this diagnostic; SPI1 holds
input scripts and output records. Production may NOT adopt that RAM mirror.
Effects replay original sparse state changes and validate address/A/point/
parameter/order. Every phase checks result, callback count and two32-bit state
sums; each batch checks all65536 source bytes exactly; final all128KiB SPI
contents are compared. Full-state snapshots are gzip-compressed on disk and
input patches avoid an820MB raw fixture. Per-case sums alone are not claimed
as byte-for-byte full state proof; exact full state proof is at batch boundaries.

Native run1 uses serial memory commands. Native run2 uses the SAME frozen ROM
and vectors with an independently hashed checker that pipelines up to4 writes
or8 reads. Measured8 read-only commands: serial0.05059s versus pipelined0.00551s,
identical returned memory. No emulator/compiler/game logic modified. Both runs
were live when run2 started. Run2 TERMINAL PASS exit0: all12528 phases, all
batch64KiB source states and final128KiB SPI exact, R1zero/SPstable, guard3823.
Sampled FIRST phase per32-case batch244..94898 clocks includes diagnostic SPI
access and effect replay; not a worst-case full game/frame/IRQ budget. Run1 was
intentionally interrupted only AFTER this full pass; its partial run is retained
with intentional-stop.json and KeyboardInterrupt evidence, not a pass/failure
of collision logic. No frozen program was rebuilt.

## Remaining real game work

AVR logic qualification above passed; native effects are still replayed.
Main CavernFrame/OpeningFrame
still lacks actual common player controller/collision/ground/side ownership and
joined enemy/combat/lifecycle/health dispatch. None of these tests authorizes
entering north with181; active enemy types other than pot still error9.
State inventory now has147 distinct literal globals versus197's94, before
dynamic actor/object/inventory/room table accesses. They do not all require new
bytes: existing canonical owners must be projected deliberately. The unallocated
197 F700..F77F128B candidate cannot simply hold147 literals plus a header. See
player-state-inventory.json; it is a partial inventory, not a layout allocation.

Next bind real state without duplicate mutable views, implement real mandatory
world/ground/side/effect owners, respect original phase order/liveY-versus-renderY,
then earn the room17 fight/chest using normal controller input and renderer.
Source replay is a diagnostic tool, never a gameplay replacement.

All deployments must remain ONE padded.UZE with concatenated program/data via
packrom dependency=. No external SD runtime files. Intermediate fixture files
are development evidence only. Full new-game-to-ending and later dungeons,
file/reset/power-loss persistence, full combined IRQ frame budgets and physical
SD/SPM/video/audio/controllers/EEPROM endurance remain unverified.

198 evidence archive verified: default/evidence/cavern198-source-player-collision-delta-20261213/evidence.tar.gz (original M14Test root),9131406B,2226members/21hardlinks, SHA7dacb8885eef1d4dfb5e3caa7590b451f7749403e6e905f7090e3ce696ada831; parent197 f5d5e16dad41b42137d58bb0a0edd2138f8c2f1677c72cb131ee4e3ae1f9a99a. All181/180 runtime/checkpoint and frozen diagnostics through198 reverified. Serial reference intentional exit130 after161validated batches/5152cases; its interrupted handler received a pending SPI memory reply under the misleading regs key, not reliable CPU-register evidence. Qualified native2 terminal exit0 supplies actual register/SP assertions.
