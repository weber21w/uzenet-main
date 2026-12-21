# Cavern199 — sparse player ownership and faster phase projections

Whole-game goal ACTIVE/unfinished. Previous198 goal turn was progress: source
player collision/background/map logic and12528 source/AVR comparisons.199 now
implements real sparse SPI state access and movement phase projection/boundary
ownership. No playable199 game bundle. Latest normal playable181 and controller-
earned checkpoint unchanged; north active unsupported actors still error9.

## Canonical source bus

cavern_player_source_bus.h maps source addresses to existing REAL owners, not
an emulated64KiB GB RAM image.126 literal globals:39 in existing shared44 combat,
6 in existing health payload,81 new transient globals. New payload81+header6=87B
at SPI1 F700..F756 in the197-qualified128B F700..F77F reservation;41B remains.
No production CPU static allocation. Lease{file,active,error} is3 caller-owned
scratch/stack bytes. Existing motion51/sword42/health9 source views are temporary
phase projections; never retain independent mutable views across callbacks or
actor/compositor ownership. Header constants DATA/MAGIC moved from combat/health
headers to cavern_runtime_layout.h with identical original values/ABI.

All832 actor bytes (52x16) map to original C200..C4FF tables with the C3C0 page
GAP preserved, C5D0 thrown bytes, and interleaved D580..D5BF hitboxes. C3C9/C3CF
are globals, NOT a fabricated actor table. Raw sourceXY and C140/C142 box centers
convert once to native shared44 coordinates (8/16 offset). Raw C5B0 remains an
independent private byte, preserving nonboolean values. Shared sword.box[0] is
derived from raw C140 presence and raw C5B0; writing either refreshes kind. Open
rejects an inconsistent kind rather than silently accepting stale combat state.
Live FF99 maps shared hero.y; C145 renderY snapshot remains separate/private.
Source DB94 subtract/DBC7 invincibility/FFF3 wave route to shared combat, not the
stale copies in the health phase payload. Source medicine/health/max/add/low
flags route to their existing health bytes. Native fractional health is never
reconstructed from Actor.hp/HUD.

Source D700..D710 is17 padding bytes; D711..D7FF are239 object bytes; D800 begins
WORLD STATUS. Legacy constructor256-byte D711..D810 snapshot includes17 world-
status bytes at its tail. The source bus deliberately does NOT use that stale
snapshot as a current world-status authority. D800+ requires actual fact owner.
New default/cavern199/CAVERN.DAT35712B preserves every original actor/object
byte/first4metadata bytes, adds actual original31-room padding at metadata+4..20
and native schema magic0x31524250 at+21..24. SHA
c5e3eb25d4e808afe92f1c2210a67a01771528c004ffbbb9c494f116a972e4ef.
All actual source padding bytes are exported by original constructors, not
invented by a clamp/constant at runtime. Bus seed/open reject absent/stale room
schema. The current playable181 payload has no such schema and MUST NOT be
wired to this bus. Use fresh assets/programs in the eventual new padded bundle.

Inventory, room identity/status, PPU, FX and every otherwise-unmapped address
require explicit FACT_READ/FACT_WRITE macros. Unavailable handlers fail and
latch the lease error; subsequent accesses do not mutate/read state until a NEW
lease opens. No guessed zero or missing-owner success. Source writes preceding
a failure remain: no rollback promise. Unknown reads leave the caller's output
unchanged. The actual native fact/owner-entry/save/room integration remains to
be implemented; a diagnostic external fact is not a production substitute.

Seed is explicit AFTER real selected-file combat/health and versioned room data
are available. No constructor-full-health seed or hidden grant. File0..2, magic,
ABI length and box-kind checks precede successful open. No file switch, room
pool replacement or competing common-state owner is allowed during a lease.
Close before health/enemy shared44 caches become authoritative; do not read
stale low SPI while those phases hold mutable shared44 in compositor scratch.
Enemy result callbacks receive the live shared44 pointer; later FFE9 scratch
writes need the real private source owner without inventing another hero copy.

## Movement adapter and optimization

cavern_player_motion_spi.h runs actual197 walk/air/final/Z against a temporary
51B view. Before a mandatory callback it flushes changed source fields to their
real owners; after the REAL callback it reloads them before continuing. Missing
callback latches failure and stops at the original pre-effect state. It does
not reset the saved renderY snapshot or keep a second mutable hero state. The
six real map/draw/run/side/ground/splash effects still need native implementations;
diagnostic source trace replay only proves state boundaries/orchestration.

Initial binary-search lookup for every known field cost74923..394434 sampled
phase clocks, including diagnostic SPI/effect replay. Added306B immutable
PROGMEM native-address/delta tables for motion/sword/health. These route to the
SAME mutable canonical bytes, with no new CPU or duplicate player state.
Generic/custom source views still use checked sparse lookup. Known oversized
views reject before mutation. Native samples fall to17598..95735 clocks.
All256 sampled phases improved75.515..77.021%; aggregate sampled reduction
76.07395%. Comparison explicitly verifies identical8192 source51-byte inputs,
modes, original callback traces and51-byte outcomes; unrelated random private
bytes differ between fixture revisions. This is not a full-frame/IRQ budget or
worst-case owner timing claim. See fast-view-comparison.json.

## Proof and frozen revisions

Host:1214 owned addresses (126globals+832actor+256padding/object), six values
each=7284 mapping tests; all other128KiB SPI bytes preserved per write except
intentional derived kind update.384 typed view roundtrips, generic view,22
corrupt-header rejections, all3 files/wrong-file/missing external/closed lease,
D800 status-vs-tail alias, independent liveY/renderY, six missing motion effects.
8192 original197 full source phase contracts run through the sparse owners,
including pre-effect commit/post-effect reload. Source1/2 older room-format
fixture passed; source3 adds versioned room data; source4 fast tables; source5
bounds/custom-view coverage. All pass. Existing8192 health-SPI ownership cases
rerun after moving identical header constants; exact previous vector hashes.

All THREE native revisions TERMINAL PASS exit0:8192 source motion phases and
7284 mapping checks each, complete128KiB SPI exact before/after mappings, R1zero/
SPstable, guard3617. Frozen program paths must NEVER be rebuilt:
- bus-harness/BUS199.UZE61952B, SHA2f8262244c624cc64884c84728947a4ba60de494976c588f79d96f3645bf4fb3,
  5102text/223diagnosticstatic, initial room-schema-unchecked revision.
- bus-harness2/BUS199.UZE61952B, SHA497df30c2083c999f23e3aaa3cde48ad236f1434bb33e06a6a7c143464cea987,
  5164text/223diagnosticstatic, versioned room prefix rejection.
- bus-harness3/BUS199.UZE61952B, SHA361e230569f754368c44a65874dabec0333c4302a7eb542761079e3c37e260f1,
  6452text/223diagnosticstatic, faster views plus AVR sword/health/custom-view/
  oversize/stale-room/file/closed-lease checks. Extra diagnostic code and lookup
  tables mean these text totals are NOT a net production flash-growth measure.

Native fixture SPI0 contains batch scripts/output; SPI1 contains actual canonical
state/pool/objects, NOT a source64KiB RAM mirror. One-byte external DBAE fact and
source51-byte callback traces are DIAGNOSTIC ONLY. Full source callbacks/native
side/world/ground/effects are not claimed implemented. Original normal controller
movement/fight/rendering is not proved by these fixtures. Logs/proofs preserved.

## Next real work

Continue with mandatory native player map/ground/side/static-sword/draw/effect
owners and real owner-entry/selected-file/room/health synchronization. Respect
phase caches and one canonical source authority. Bind the controller and joined
enemy/lifecycle/health/result dispatch to CavernFrame/OpeningFrame, then earn
room17 fight/chest with normal controller input and actual renderer. Do not
enter unsupported north enemies with181 or substitute replay fixtures in-game.

Always ONE padded.UZE with all programs/data concatenated via packrom dependency=.
No standalone runtime SD data files.199 CAVERN.DAT and harness vectors are build/
evidence intermediates, not extra deployment requirements. Whole new-game-to-
ending/later dungeons/save-reset-power-loss and physical SD/SPM/video/audio/
controllers/EEPROM endurance remain unfinished; no hardware result or goal completion.

199 evidence delta verified: original M14Test/default/evidence/cavern199-sparse-player-state-delta-20261213/evidence.tar.gz, 8603913B, 2308members/50hardlinks, SHA0e466f3a06ce15d195d871f5377b8d19a9c2aa68fa96b6a818ed80bff271a46c; parent198 7dacb8885eef1d4dfb5e3caa7590b451f7749403e6e905f7090e3ce696ada831. All frozen diagnostics through199 and181/180 runtime/checkpoint hashes reverified. Source/export/health regression and all3 native199 runs terminal exit0. No playable199 game or whole-game completion claim.
