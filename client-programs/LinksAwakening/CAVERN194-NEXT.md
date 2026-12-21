# Cavern194 — original health ledger and shared SPI phase

Whole-game goal remains ACTIVE. Latest normal playable bundle/checkpoint remains181.
There is no playable194 bundle. CavernFrame still supports pots and the inactive
warp only; enemy types fail with live_error9. Never claim this core proof is a
normal fight or authorize walking north from181 on that basis.

## Health ownership

New cavern_health.h reproduces original02:6317 UpdateHealth. Store health in
EIGHTHS of a heart, not the legacy native Actor.hp half-heart display. The ten
bytes are health,max,add,subtract,medicine,invincible,low_delay,low,wave,hud.
Low warning updates every field; buffered health changes require odd frame and
no pending draw commands. Healing takes priority; full healing clears the add
buffer and can fall through to damage. Medicine decrements the real inventory,
restores health8, adds128 to the heal buffer wrapping, and sets invincibility160.
Crucially HUD commands were queued BEFORE medicine: hud0 and health8 coexist.
Never infer death from the coarse HUD mirror or overwrite that queued snapshot.
Original HUD displays any nonzero eighth-heart remainder as half a heart.
Maxima0..14 follow the original threshold table, including unusual0..2 values;
ordinary source saves use3..14. Larger corrupt maxima explicitly fail128 without
mutation rather than reading beyond the native table.

New cavern_health_spi.h reserves16 bytes at SPI1:1FEA..1FF9: six-byte file/size/
magic header3148434B then ten-byte ledger at1FF0. Six bytes remain before2000.
This fits the189-verified boot/menu/scroll reservation1FA4..1FFF and leaves the
193 terrain queue1FD6..1FE9 untouched. Runtime state is explicitly seeded only
AFTER real hero/file/chain mailbox state is available, never from a temporary
full-health room constructor. This is not an EEPROM/save implementation.

Each health phase reloads shared44 combat state, assigns its subtract,
invincibility and wave into the health ledger (not addition), runs health, and
persists the same three fields back. Shared combat state is authoritative for
those fields. Health executes BEFORE enemy updates; new collision damage waits
for the next eligible health tick. Owner consumes returned HUD1/medicine2/
low-sound4/pickup-sound8 requests in a namespace distinct from combat.events.
Caller invalidates cached_graphic and borrows existing128 bytes: health0..9,
combat52..95. No new CPU static state. Missing/bad/wrong file stamps fail128;
no implicit initialization and no SPI writes on rejected frames.

## Source and native verification

Original source versus host:8192 health updates, including healing/damage
priority, both frame parities, draw-command gating, low warnings, medicine,
queued HUD contents and actual source heart-tile commands. Coverage separates
maximum/frame/mode/pending schedules. Earlier health1 run completed comparisons
but failed writing vectors under ENOSPC; health2 passed with correlated coverage;
health3 is the corrected final source result. No frozen ROM existed then.
Source vectors input SHAe9502cad9968c684fa8c80b2ef5dfa656fb184b7197c7e2ad54927af8ed1d567,
output8983c292078c965cb3e445f2ae016f13709c5b7574611eaf44ef75dfa4a9e3a9.
Host SPI:8192 cases with deliberately STALE health subtract/invincibility/wave,
random shared44, full128KiB canaries and untouched workspace; invalid/missing/
wrong file and unsupported max reject without SPI writes. Independent native
vectors retain original-source expected health and derive only three shared
field updates; they are not generated from the tested native result.

Actual AVR passed all8192 cases in128 batches. Full128KiB final SPI image exact,
terrain queue preserved, R1zero/SPstable, guard3709. Diagnostic1744text/131static;
production health code adds no static CPU bytes. Sampled FIRST ROW of eachbatch
(mode0) health phase3266..3276 clocks; this is NOT worst-case/composed timing.
Frozen padded diagnostic HEALTH194.UZE SHA54d0fa6d7a7ef0d65b1ccef7b4ea783f20795ccd551704b6d21e2bffa3bda594.

Native proof status is recorded in default/cavern194/native-health1/results.json
or failure.json. See frozen health-harness/frozen.json for every exact source,
vector, ELF and padded HEALTH194.UZE hash BEFORE first execution. Never rebuild
this executed/frozen path; use a fresh harness directory if changes are needed.
This diagnostic uses SPI API-fed vectors, not an external runtime game data file.
Final game distribution still must be one padded dependency-packed .UZE.

## Next real integration

Connect actual source hero/sword controller/timing, frame gates and health phase,
then189 shared enemy scheduler +190 results +191 explosions +192 logical terrain
+193 graphics queue. Bind real file selection, damage/audio/HUD/medicine events,
kill counts/history/flags, item/drop pickup, type5 debris and transient FX. Actual
normal room17 fight/chest must run from earned181 checkpoint without suppressing
children/drops/actors. Chest event61/content1A needs real opening/grant/flags and
presentation. Generic attack14/invincible countdown are not source timing proof.
Do not round-trip fractional health through legacy half-heart hp or reseed on
room changes. Other program images need a coherent ledger/save migration too.

Measure the fully composed owner with rendering/interrupts;193 render-only
16-patch204568 clocks does not establish a combined combat budget. Later
dungeons, newgame-to-ending and reset/power-loss remain unfinished. Physical
SD/SPM/video/audio/controllers/EEPROM/endurance validation remains outstanding.

ARCHIVE194 VERIFIED:2209 members/44 identical hardlinks/3428273 bytes, SHAa7c29af6a0d6fb0a068d5254ce63da4b7c9f45d6eb391578b76f3b1eeccea383. Parent193 chain required; every member read back;181/180 runtime/source and frozen diagnostics through194 reverified. Production compile still49546flash/3752static; no actual health/enemy/controller owner binding or new playable bundle. All own194 build/native/archive jobs terminal and passing. Latest earned181 checkpoint unchanged. Goal ACTIVE/unfinished.
