# Passage171: fine collision and directional ledges

The whole-game goal remains active. Authoritative worktree: `/home/datastream/dev/uzebox-master/demos/M14Test-kiki-bridge-work`. Never rebuild executed171 or older images. Passage172 fixes the caller input issue described below and supersedes171.

One padded dependency package: `default/keyhole171/LINKAWAK.UZE`,22446080 bytes,SHA256 `c5d721fc9c6ec9264b51575df79ab3350a4aebcfe2ff1b1c9fc390ccdf77c2a5`. Only RPATH changed from170;28 other programs,84assets,112entries and all112offsets preserved. Deployment requires only the UZE. RPATH57300flash/3529SRAM.

Production `Walkable` now reads original passage fine flags7C..8D from the resident table. Host4608original points match, correcting2304old mismatches; all5owned asset tables match the first72original bytes. Unplaced8E/8F remain unsupported. Source ledge helper matches131072trigger cases and48Z curves. Ground collision integration has6bytes state;12collision probes normally mean6held frames. This is not full source input/air/corner/terrain parity.

Actual AVR diagnostic `ledge-harness/PLEDGE.UZE` SHA332ee2669085b66c0430f4edc6d2dad8ddc4fcecd3353e9ffccda1e8e9f51c79: native-ledge2 passes4608fine points,24charge pairs,116XYZupdates/four directions, SPI preservation,R1zero and740-byte guard. Synthetic diagnostic geometry is not a controller route. native-ledge1 is DISQUALIFIED: RUN_TO at the same RET sampled the first phase repeatedly. Its apparently passing results are invalid; retain disqualified.json. Corrected checker steps past RET and enforces coverage/sequence.

Real earned-key route attempts: native-route1 travels C6 to actual C9, then static planner fails; native-route2 resumes that exact state and reaches CA(0,96), then fails to plan to upper stairs. These are not return-route proofs. native-game2 passes177controller preparations, CA -> C9 -> old Items170 -> new RPATH171. HP9/key6/all104facts preserved, live video, zero checked errors, actual SPM/full FLASH verification,406-byte guard. Wrong-direction D0ledge blocks12held LEFT attempts. Positive game ledge, Richard return and Key Cavern gate remain unverified.

171's adapter supplied the attempted axis as facing and synthesized held input.172 fixes that caller while preserving171 immutable. Use172or later for subsequent work.

Original map0B..1F uses direct16column transition arithmetic, confirmed21504original cases. compile_rooms.py's previous8column inference was wrong and has been corrected for future exports in172. Do not change current RPATH +/-16 based on the old comment. Existing passage physics match source; do not invent warp targets or bypass maze history. Original02:715F..716E/7468..74AC also applies special effects to7C/7D doors; occupancy alone does not implement these effects.

provider-key failed metadata validation because tmpfs directory order assigned game cluster4 instead of source cluster2. provider-key2 using normal /tmp passes; non-VFAT chunks identical. This is metadata refresh only, not a gameplay reset. Keep normal /tmp for emulator/provider runs; host/build/package work may use /dev/shm.

Current next step:172actual input qualification, original door thresholds/warp selection, actual Richard return or correct exterior continuation, then source166 B5 graphics/clock +165edges/offscreenOBJ +164key6/C0/timer223/audio +70tail/status/patches/entrance. Extended KEYHOLE.DAT must be embedded inside a future single UZE. Key Cavern/rest of game, full new-game/save progression and physical hardware validation remain unfinished. Public release unchanged.
