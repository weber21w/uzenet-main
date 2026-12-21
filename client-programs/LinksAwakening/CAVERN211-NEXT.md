# Cavern211 — native default controller and item input

Whole-game goal ACTIVE/unfinished. Keep one padded game .UZE with program images
and all assets/data embedded using packrom dependency=. No runtime SD companions.
Normal playable frontier remains181; no new earned progression is claimed here.

cavern_player_control_spi.h implements the original02:4287 default controller
sequence directly over the existing sparse source owners, preserving counter,
walking, interaction, items, airborne motion, attack-step, sword/spin geometry,
shovel, weapon draw, carry, ocarina and charge order. The blocked-ocarina branch
retains its original clear-speed/ocarina/ground order. All six native motion
callbacks from208..210 are used, rather than diagnostic callback replays.

Native helpers include walking/swimming/carry/shield animation; full raw-byte
sword/spin tables and adjacent-code aliases; charge/spin release; B/A item gates
and held/fresh ordering; shield collision boxes and NPC/text asymmetry; sword
start/direction/RNG/noise/full-health level2 beam; boots charge/running effects;
feather jumping including side collision; rod start and actual209 draw/spawn;
interaction/pulling thresholds; ocarina counters/cancellation/song transition
state; and shovel timer/pose state. Unknown dialogs, terrain commands, item
bodies, musical-note spawn, song end/music restore and actual digging still
require semantic effect owners and reject at the exact source prefix. An
unimplemented callback never succeeds without doing the work. See LC_E sites
for all remaining boundaries. No synthetic GB register context is supplied;
implement each semantic boundary with the real caller contract before enabling.

Generalized cavern_player_draw_spi.h's constructor to
CavernPlayerProjectileSpawn(type,parent,slot). Rod retains its existing type4/
parentC017 wrapper. Fresh level2 sword uses actual typeDF/parent1. Original reset,
property initialization, wrapped parent aliases and post-reset signs/order remain
intact, including a parent slot equal to the allocated slot and full pools.
Property data must come from a real required owner; fixture flash rows for4/DF
are explicit diagnostic capabilities. No manufactured default properties.

Source item-entry B=0 is established by walking animation in Default; the direct
CheckItemsToUse comparison supplies that same caller ABI. RNG consumes actual
FFE7+C13D+FF44 byte sum/rotation, but fixture RLY/seed values are explicit facts,
not a real native PPU clock/RNG bootstrap. Current facts include101 explicit
external addresses (including6 legacy rod VRAM aliases). Private115/serialized160
ABI, canonical shared combat/health/FX/hero/side/pool/object owners are unchanged.
The fixture's source health remains eighths of a heart; no Actor.hp conversion.
The source C145 pre-motion Y-Z snapshot is supplied independently of live FF99.

Host evidence: default/cavern211/control-source.json. All9216 original-source
cases pass, with full128KiB SPI equality per case and1792-byte input/output
records. Sets:4096 random helper,2048 full Default,1280 all-byte direction/state
aliases,1024 fresh sword/beam,768 targeted boots/feather/rod. Source Default is
entered3317 times and completes3229; other entries include sword-start1024,
boots232, feather240 and rod draw129. Counts are observed entries, not successful
projectile spawn counts. Both sides stop at93 song-end,70 Marin dialog,12 note
spawn and2 dig boundaries with identical pre-effect source state. Other declared
foreign boundaries are not claimed covered by this set.

Development host1 had a fixture error: expected shared derived box-kind retained
its pre-phase value; host2 corrected it and passed7424. After adding sword/beam,
host3 classified the now-native generic spawn3B86 as foreign; host4 recognizes
actual return1432 and passes8448. Host5 adds targeted controls/counts and passes
9216. These were unfrozen host recipes, not overwritten native evidence. Logs
are retained in default/cavern211/development-logs. No frozen211 path is rebuilt.

Frozen native fixture: default/cavern211/control-harness/CONTROL211.UZE,
SHA9fd94de84fa8c3ad6aad6546cfa6c3b16d23be67983932bfb2af9f5dd7db2e47,
padded61952 bytes; text45154,data4,bss483 (includes128 diagnostic workspace plus
seed/owner/fixture state). Source211 snapshots, source vectors and all file
hashes frozen before execution. This is an API-driven diagnostic, not a playable
release. Vector binaries are test intermediates, never runtime SD dependencies.
Native qualification PASSED:9216 cases/all1792 bytes per output record, final
128KiB SPI exact, R1zero/SPstable,3353-byte guard. Invalid dispatcher kind latches
and repeated calls/closed lease reject without changing SPI. See
native-control1/results.json and verified-summary.json.

Next required normal-play work: bind actual selected-file source boot/entry,
health ledger, inventory/controller facts, source timer/RLY/VRAM/property owners;
implement remaining item/dialog/terrain/music effects; source full-frame clears
and count rebuilds/equipment and hero/actor OAM, then actual player/enemy/health
ordering. Preserve207 menu/asset restoration and failed-frame presentation gate.
Qualify normal room17 fight/chest from the earned181 checkpoint, then continue
later dungeons/new-game-to-ending/save/reset/power-loss. Measure combined flash,
SRAM/stack and frame budget in a fresh integrated game image; diagnostic45154
bytes does not imply it can simply be added to the old game program. Multiple
internal program images are allowed inside the one padded dependency .UZE.

Normal181 UZE SHA0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5,
checkpointf6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8.
North remains unsupported-active-actor error9. No211 controller progression,
visible pixels, real-time full-frame fit or hardware claim. Physical SD/SPM
latency and endurance, video/audio/controllers/EEPROM and save-power-loss
validation remain outstanding.

Compile/link-only optimization probe budget-lto reuses frozen source211 and adds
-flto: text44532/data4/bss482, saving622 text bytes and1 BSS byte versus the tested
configuration. It is not executed and is not selected. No semantic, stack, frame
timing or combined-game fit claim follows from that size probe. Keep the tested
frozen CONTROL211 path unchanged. remaining-fact-owners.json lists the101 explicit
external addresses with65 disassembly symbol names to guide actual owner binding;
it is a dependency inventory, not proof that those owners exist.

211 evidence delta VERIFIED: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern211-native-default-controller-delta-20261214/evidence.tar.gz; 10655464 bytes, 2398 members/37 exact duplicate hardlinks, SHA883e05577116ad05e09b971a714c0ef6eb1d57a8c16eca6d88603db3548d3392. Readback/member bytes, parent210 chain and all frozen diagnostics through211 plus181/180 runtime/checkpoint reverified. Own host/build/native/archive jobs terminal; do not rebuild frozen211. Goal active, normal frontier181 unchanged.

Timing follow-up from immutable native results:303 sampled first-row Default calls range99285..309771 cycles; worst sampled case5992 (batch749), followed by5312/5176/4112. These exclude full game frame work and use diagnostic fact ownership. Several isolated controller paths already exceed the historical212800-cycle preparation target; actual owner binding must include profiling/optimization rather than treating correctness as frame-fit proof. The unexecuted LTO size probe does not establish faster execution.
