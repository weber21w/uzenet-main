# Cavern201 — native transient FX allocation, lifecycle and source sprite emission

Goal ACTIVE/unfinished. Prior completed200 goal turn was progress; pause/status
turn intentionally made no implementation progress. Resumed201 adds actual FX
state handlers. NO new playable201 package or normal progression advancement.
Latest verified playable181/checkpoint unchanged; north unsupported types error9.

## Active writable worktree

Work continues in /home/datastream/dev/uzebox-master/demos/M14Test/active-port.
The previous M14Test-kiki-bridge-work sibling is READ-ONLY under the resumed
sandbox and retains earlier/unverified201 fragments. Do not resume edits there.
Root sources/tools copied here; historical default entries are read-only links;
current default/cavern201 is a real writable directory. WORKSPACE.json records
this migration. Archive destination is the parent M14Test/default/evidence.
Do not rebuild or mutate historical frozen programs through those links.

## Implemented

cavern_vfx_pool_spi.h: actual00:0CC7 highest-free allocation. Full pool decrements
C5C0, wraps FF->15 and REPLACES the occupied slot. Never rejects a normal full
pool. Cursor only read when full; irrelevant invalid cursor may remain unchanged
on a free-slot allocation. Type0 still writes position/timer15 as original.
Returns original HL=C520+slot, NOT the native storage address. Real source
C510..C54F map to SPI1 FC40..FC7F64B. Source C5C0 cursor is canonical private
state. No actor shadow pool or VFX allocation by fake no-op. Running00:1756
uses exact frame&7/Z/blocked/air gates, dust11/noise7/y+6 versus shallow-water
splash12/jingle14. Collision0CC7 and motion callback3running/6splash now execute
these native helpers; map remains actual200native geometry. Other motion
handlers still explicitly require real owners.

cavern_vfx_update_spi.h: all13 original02:5567 render handlers,16-slot15..0
frame ordering, countdown, expiry, offscreen type clearing, sprite commands,
source OAM allocator wrap/flicker and stair activation/warp check54E4..5566.
Transition/expiry CLEARS type but STILL dispatches the saved type once. Timer0
does not overwrite MP0; offscreen Y clears type but preserves stale MP2 and
still returns to the handler. Poof terrain checks CURRENT type after clearing,
not saved dispatch type. Source coordinate/flags/tile bytes wrap identically.
Full auxiliary-byte ROM windows preserve adjacent-code/table reads for all
C590 values; no invented direction clamp.1171 original ROM table bytes exported.

Rumble9 emits its blocking/shake/noise/music countdown state. Its tile-changing
block at5693 and poof terrain helpers5ED3/5F5C require a REAL callback and stop
at the original pre-effect state when absent. These terrain effects remain
UNIMPLEMENTED. FX source sprite/OAM emission is NOT a native Mode14 pixel
consumer: graphical display of these FX remains unfinished. Audio/fade/room
consumers and real game dispatch remain unbound. Do not claim FX gameplay complete.

## Ownership and ABI

Append29 globals to200's86 preserving all prior offsets: cursorC5C0, auxiliary
C590..C59F, C123/C3C0/C3C1/C167/C155/C5AF/C1A7/FFD9/FFDA/FFAC/FFAD/FFAE.
115 private bytes+6header=121B F700..F778,7B remain in128B reservation.160 globals
mapped total. New count115 rejects old86-byte sessions; explicit real-state
owner-entry reseeding remains required. No new production CPU static allocation.

FX64 atFC40..FC7F, original source dynamic OAM C030..C09F112B atF680..F6EF,
nonrunning-dust fixed OAM C000..C0078B atF6F0..F6F7, FX owner6header F6F8..F6FD
(magic3158464B/file/length64). Two bytes F6FE..FF remain. The120OAM bytes are
actual source phase commands, not an independent actor simulation. Other fixed
hero OAM C008..C02F still needs its real owner/consumer. OAM offset0..95 includes
unaligned fixture values and all four-part lava writes within the112-byte tail.

Source player seed/open now REQUIRE a valid FX header for the same selected
file, as well as combat/health/versioned room headers. CavernVfxStateSeed must
receive explicit real FX64/OAM120 entry snapshots before seeding player115;
never implicitly clear/reseed on missing state or inventory close. Idle existing
compositor scratch can supply these seed buffers; no new static arrays needed.
Close source leases before enemy/health scratch takes shared44 authority.

Memory qualification: unchanged frozen188 controlled game fixture, cold boot/SD/
powder +221 renders/55 real menu open/close pairs preserves all192 candidate
bytes across FC40..FC7F andF680..F6FF, no watched writes. Existing actual scroll
formula endsEFFF, banners endF67F, navigation beginsFC80, actor/jobs/player
regions disjoint. This is CURRENT-writer qualification, not all-future-owner or
normal route proof. Requalify expanded layouts and respect file/room transitions.

## Verification

Host original instructions:8482 cases (2168allocation,2048running,2048single
render,2218full-frame), all160 globals/FX64/OAM120/4 explicit foreign facts exact,
all other128KiB SPI bytes canaries each case.924 full-pool inputs; exhaustive
all16 valid cursors/all16 free slots,40 consecutive full replacements,10 complete
non-terrain effect lifetimes, all13 render types, timers0/1/transition/finaldraw/
offscreen/byte-wrap/crowding/auxiliary-byte cases.217 terrain owner rejections
(5693=125,5ED3=42,5F5C=50) match exact pre-effect state. Six corrupt FX-header
bytes and invalid file rejected without SPI mutation. No source routines mocked
before an explicit foreign-owner boundary. Source1 passed; source2 broadens
cursor/free-slot/sequential coverage and actual header validation, also passed.

Actual AVR native-fx2 TERMINAL PASS exit0: all8482/all384 output bytes each,
final complete128KiB SPI exact, R1zero/SPstable, guard3587. No full GB-address RAM
image in native implementation. Compositor work128 remains untouched by FX
handlers. Sampled FIRST row per32-case batch only covers allocation and some
single-effect lifetime frames: allocation2531..8780 clocks, sampled frame
13081..26753; do NOT infer running/single-render/16-active worst cases or full
IRQ/render/audio frame budget from these samples.

fx-harness/FX201.UZE padded61952B SHA
b70df47a572504aa4ba6fedb505286e00b4142c76d70c3d90ccf832f2d24f191,
8420text/0data/253diagnosticstatic. Never rebuild this executed/frozen path.
Native1 could not create a localhost socket under the new sandbox; emulator
never launched. Native2 uses the SAME frozen ROM/vectors/check logic, isolated
output directory and hashed checker, with scoped local-emulator permission.
The denial/terminal logs are retained; it was not an AVR/program failure.
Source bridge tests additionally verify collision0CC7/running/splash dispatch
against the original direct helper results and full128KiB canaries. Those
connection checks are HOST proof; allocator/render math/storage have AVR proof.

## Next actual work

Implement the Mode14 consumer for the source OAM bytes, real asset/palette
loading/restoration, and required terrain callbacks. Preserve static dust's
intentional first-two-hero-OAM override, dynamic source OAM ordering/wrap and
source scanline/priority rules. Negative source X1..7 needs partial LEFT-edge
clipping; the existing u8 Draw API must not silently discard that whole sprite.
Do not claim sprite bytes are displayed pixels. Integrate real ground/side/
sword-static/motion-state/draw/facts/file/entry/audio/transition owners and full
CavernFrame/OpeningFrame order; then earn room17 fight/chest with normal controls.
Source1794 includes753Aground and sword/magic-rod OAM/projectiles, not a pure draw.
No replay or missing-handler no-op may be shipped as the final implementation.

Always ONE padded.UZE containing all programs and assets/data via packrom
 dependency=. No separate runtime SD files; rawDAT/vectors are development
intermediates.201 retains199 CAVERN.DAT35712B SHA
c5e3eb25d4e808afe92f1c2210a67a01771528c004ffbbb9c494f116a972e4ef.
New-game-to-ending/later dungeons/save-reset-powerloss and physical SD/SPM/
video/audio/controllers/EEPROM endurance remain unfinished. No hardware proof,
new normal playable frontier, or whole-game completion claim.
