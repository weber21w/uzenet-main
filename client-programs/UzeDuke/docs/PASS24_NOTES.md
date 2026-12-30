# Pass 24 — MAP01 permanent doors and switch floors

MAP01 uses several classic actions that were previously interpreted as if every
special door were simply the sector behind its trigger line. That works for
manual doors but is wrong for tagged walk/switch actions.

Pass 24 separates manual and tagged door triggers in the IWAD generator. Tagged
USE and WALK lines carry a compact 16-bit target-door mask. Doors opened by
specials 2, 31 and 103 are marked in `DOOM_DOOR_STAY_MASK`; the normal door
state machine then stops at the open height instead of entering its wait/close
phase.

Special 102 reuses the lift/moving-floor machinery. Its tagged sectors lower at
normal floor speed to the highest neighboring floor and enter the existing
stay-bottom state. In MAP01 sectors 46, 47, 50 and 51 lower from 112 WAD to
48 WAD permanently.

The resulting MAP01 dynamic actions are:

- type 1: four normal manual open/wait/close door linedefs;
- type 31: two manual open/stay doors;
- type 103: two switch lines opening tagged doors permanently;
- type 2: one walk-over line opening a tagged door permanently;
- type 102: one switch lowering four tagged sectors permanently;
- type 62: one reusable lower/wait/return platform.

No new permanent door or floor SRAM arrays were added.
