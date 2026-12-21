# Cavern187: active/death lifecycle and old-state rendering

Whole-game goal ACTIVE and unfinished.186 was progress: joined physical combat
and actual AVR/SPI comparisons.187 adds normal/death render scheduling, real
flash art, shadow requests and lifecycle through retirement. Worktree is
`/home/datastream/dev/uzebox-master/demos/M14Test-kiki-bridge-work`.
ONE padded `.UZE` containing every program and data payload via packrom
`dependency=`. Diagnostic fixture inputs are development-only.

## Playable baseline

Still `default/cavern181/LINKAWAK.UZE`,22766943 bytes, SHA256
`0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5`.
Earned `default/cavern181/native-game1/checkpoints/Link_s_Awakening_DX/slot_5.czs`,
SHA256 `f6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8`.
There is NO187 playable game bundle. Current cavern_native/combat/opening/menu
still use181 pot-only behavior and unknown actor error9. Do not enter north
in181. Never rebuild executed programs or frozen diagnostics through187.

## Lifecycle and rendering

`cavern_enemy_core.h` now exposes `CavernEnemyCorePrepared`, retaining the old
snapshot/timer wrapper unchanged.5598 frozen186 source records were replayed
through that wrapper: every112-byte result matched (`active-core-regression.json`).
This gives lifecycle code a point to queue rendering after counters but BEFORE
AI/contact/recoil modifies the record. Lethal active updates still draw active
poses and finish their original old-state AI continuation.

`cavern_enemy_lifecycle.h` joins active status5 and dying status1 for20/28/85.
It queues old XY/Z/variant, uses UPDATED death timer for death art, preserves
active-pose render while timer>=32 even when the handler then changes it to31,
increments the source Zol counter, and returns bump/expiry/kill/sound requests.
Persist the full updated52-byte record BEFORE shared-pool spawn/drop callbacks
reuse that same scratch. Pending timer0 death still requests DidKillEnemy when
interaction is paused, matching the original early branch.

Timer eligibility and interaction eligibility are independent gate bits0/1.
Paused counters explicitly clear the render flash flag, as original14:4DED
does. Merely freezing flash countdown while retaining its tint was WRONG and
was caught by the pixel comparison. Mandatory TRANSITION hook runs after old
position snapshot, before timers. It is a no-op ONLY in these transition0
fixtures; full19:7964 movement/sign bookkeeping is not implemented here.

`cavern_enemy_pose.h` selects normal/flash active/death/power-death rows and
source transition clipping. Top-down shadow requires old Z, physics bit16 and
even slot/frame parity. The job row's high bit carries that request without
another allocation. Ground types2/3 delegate for their separate water/grass
render effects. Row255 means no draw,254 means unsupported delegate.

`cavern_enemy_render.h`: actual SPI queue/read/pose-table code with one4-byte
job per physical slot in FC00..FC3F (same region as pots in their separate
room). No new persistent CPU RAM or independent actor pool. Shadow draws
first, then body, preserving original OAM priority in the overwrite compositor.
Frames use external native Draw ID160+frame; future Draw routing must use the
normalized graphic range128..128+CAVEN_FRAMES-1 for room17, bank1/CAVEN_ATLAS.
Call JobsClear at room load/frame scheduling as appropriate. DrawJobs paints
0..15, reversing source15..0 OAM allocation. Its full-room multi-actor order,
shared24-sprite dynamic OAM allocation/wrap, scanline budget and native tile
cache/IRQ deadlines remain UNVERIFIED; single-job code is what187 exercises.
Do not claim that this helper alone replaces the original OAM scheduler.

## Matching187 art

`default/cavern187/CAVENEMY.DAT`:37296 bytes, SHA256
`4ba39ee5410eb146cd3ccb8eb61874b0381a4cd1d8ffc9973110c5e6084dc205`.
Use matching `enemy-assets.h`, not185 offsets: private4087 bytes at chip0
12408..16494, atlas11550 at chip1 A000..CD1D,77 frames,55 pose rows.
All35 prior poses retain exactly the same source DAC pixels.20 new rows are
GBC palette4 flash versions of sword8/Gel2/Bombite2/death4/power-death4.
All OAM reservations for death4/power8 and disabled hardware entries retained
in source evidence. Exclude offscreen hidden sword entries at X240 when
building centered composite art. New colors6/111 require matching repacked BG;
all20480 BG pixels/1024 chest patch pixels are lossless, HUD palette7 retained,
all8 palettes' white ink4 remains191. Constructor/drop/hero tables reverified.
Atlas still overlaps inventory UI: restore atlas after menu WITHOUT resetting
actors, counters, jobs or combat state. This is not yet wired into the menu.
Flash rows35,43,45,47,51; previous row indices0..34 remain stable.

## Verification

`lifecycle-source.json`:5469 full original AnimateEntity updates, all16 slots
for each type, controlled hero inputs/RNG, ordinary and power deaths through
retirement, genuine contact/sword responses, pause fields and old-state jobs.
All52 actor bytes,43 shared hero/sword/damage bytes, events, cling, RNG,
destruction sound and Zol-counter deltas match.12 lethal hits continue through
their dying lifecycle.26 episodes retire; drops are explicitly suppressed
with DROP_TYPE255/load-order255, so this is NOT drop/history proof. Bombite
expiry stops after parent retirement; child update/interaction is not modeled.

Actual C job writer/reader and SPI pose parser emit commands whose packed art
matches882311 ORIGINAL OAM ink pixels across all5469 updates (30 visited rows).
All55 rows additionally have exporter lossless source-art checks. This is an
OAM-ink comparison, not full native framebuffer/PPU timing/BG-priority proof.
Normal and flashing airborne Gel shadows were needed for exact equality.

`native-life1/results.json`:all5469 records/commands pass actual AVR using real
SPI job storage at1:FC00 and the actual187 private combat/pose table offsets.
Full128KiB SPI image exact, R1zero, stable SP, FLASH unchanged, all frozen
files rehashed. Diagnostic guard3082 bytes.7784-byte text,670-byte static CPU
RAM includes592 diagnostic terrain bytes; NOT integrated-game fit/guard.
Frozen `life-harness/LIFE187.UZE` SHA256
`f0d6151792bb193ca471785e711c67bf739be2735d3eb5881d5d222cda26579f`.
NEVER rebuild. Input114 bytes (186 input plus gate byte); output128 includes
job4/Zol/noise/draw-count/up-to5 draw commands. Draw commands were independently
qualified against original OAM pixels on host before the AVR comparison.
All own source/build/AVR processes terminal0; failure and final logs retained.

## Next real gameplay integration

Read186/185/184/183 notes. Wire matching asset load and Draw routing; descending
shared16-slot frame lifecycle and real room transition/gates; actual hero
timing/sword phases and unrounded source health (8 units/heart); shared death
drop constructor/history, ordinary item pickup, marked bomb2 lifecycle,
Bombite-to-other-actor contact and terrain destruction; source FX/OAM budgets,
jobs and full framebuffer. Source effect allocation cannot be replaced by
clipping drawings. Preserve complete source roster/slots and all per-file facts.
Event61 reveals chest content1A; grant at source OPENING time with correct
current+stored dungeon flags and presentation. Restore atlas on menu return.
Measure full linked flash/CPU RAM/stack/timing, freeze a fresh game image,
package all data in the ONE padded dependency UZE, then actual controller
fight/chest from earned181 checkpoint with pixels/health/state/reentry checks.
Do not create a playable milestone by suppressing enemies, drops or bomb effects.

Full game, later dungeons, newgame-to-ending, saves/reset/power-loss remain
unfinished. Physical SD/SPM/video/audio/controllers/EEPROM/endurance validation
remains unverified. The goal is not complete.

ARCHIVE187 VERIFIED:2123 members/38 duplicate hardlinks/2289439B SHA4971da71ee221fb6586be0ff32865c566fea92fa4be02252cb5c482bd6e0ab58; original default/evidence/cavern187-lifecycle-flash-SPI-render-delta-20261213/evidence.tar.gz. Every member read back;186 parent chain required/rehashed;181/180 runtime/source and all frozen diagnostics through187 reverified. All own jobs terminal0. Whole-game goal ACTIVE/unfinished.
