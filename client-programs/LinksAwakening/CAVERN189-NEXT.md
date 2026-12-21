# Cavern189: shared16-slot SPI scheduler and state

Goal remains ACTIVE: implement the entire game, normal controller progression,
ONE padded dependency UZE, emulator verification and explicit hardware limits.
No new playable bundle in189. Latest playable remains181; entering north still
requires the unfinished real owner integration. Do not ship diagnostic ROMs.

## Implemented

`cavern_enemy_update_spi.h` binds the source AI, background, combat and lifecycle
through real SPI reads/writes in descending16-slot order. Reuses compositor128
bytes: actor52, common combat44, context16, two frame outputs. No additional
static CPU actor/context/combat arrays. Caller MUST invalidate cached_graphic
before borrowing scratch; callbacks preserve bytes52..127 and queue effects
without drawing during the update. Requires explicit randomness, transitions,
impact, results, effects and other-actor callbacks. No silent production stubs.
Record is persisted BEFORE result callbacks; per-actor shared hero/sword state
is visible to each lower slot. Jobs render later. Original smoke requests are
forwarded with old positions and parity, not discarded by the core.

`cavern_enemy_state.h` reserves SPI1:1FA4..1FD5,50 bytes including magic/file/size
header and44-byte state. Final powder enemy-mask bytes end1FA3; framebuffer
starts2000. DE94 is UNSAFE: actual ScrollRoute stages A000..EFFF and overwrites
that apparent inventory gap. Audit covers actual scroll formulas, both axes,
reverse directions, and listed existing write regions. Real owner entry must
seed from actual hero/file state; invalid/missing/file-mismatched state fails
instead of guessing. This is runtime state, not an EEPROM save format.

Fixed two scheduler edges before fresh native qualification: clear frame
Zol/cling outputs before rejecting invalid state, and clear derived event/poke
outputs even with no occupied actors. Empty rooms cannot replay old effects.

## Evidence and limits

Host comparison:5469 frozen187 lifecycle cases, full128KiB SPI delta exact,
20 smoke requests forwarded, invalid file3/255 rejected without SPI writes.
Whole original00:398D comparison:192 fields with all16 physical slots populated,
3072 active updates across Moblin/Gel/Bombite, plus one actual empty source frame
and one invalid-session case. All52 fields,43 source globals plus derived
outputs, jobs, RNG, cling/Zol counts and full128KiB canaries match.
Controlled HP255 avoids death and Bombite private255 prevents ignition; these
cohort cases do not prove drop, bomb-child, impact, FX or normal hero timing.

Frozen first189/update-harness UPDATE189.UZE:
996107b5da127f147428da922846438d31a3e3183e79fb7458a2e6babed8fe2c
Actual native-update1 passed original192 fields before empty-room fix.
8648 text/136 diagnostic static bytes, SRAM guard3704. NEVER rebuild.

Frozen corrected189/update-harness2 UPDATE2.UZE:
65c9c8596eb276dd1e3dfc7badf2a98e93266222b7092530c21db9708683bf7c
Actual native-update3 passed194 cases,193 actual source frames plus invalid
session; all128KiB exact, R1 zero, SP stable, FLASH/frozen files exact.
8696 text/137 diagnostic static bytes (128 workspace plus9 diagnostic bytes),
SRAM guard3703. Sampled active16-actor update maximum76117 cycles;6116 minimum
is empty frame. These exclude IRQ, hero, rendering and real drop/FX callbacks;
NOT a combined game field deadline/stack proof. NEVER rebuild executed ROM.
native-update2 failed BEFORE launching emulator because CUZEBOX override was
missing; retained empty log. No restarted live process or discarded failure.

Native-ownership1 executes unchanged frozen188/render-lab3. Watched all92 bytes
1FA4..1FFF from before boot through221 render cases and55 actual inventory
open/closes: no writes, exact bytes preserved. Real powder load exercised.
No controller gameplay claim. Both189 native emulator handles terminal0.

## Next required work

Production `CavernFrame` remains pot/warp-only and unknown actor error9.
189 scheduler is not yet included/called there. Bind actual hero sword timing,
health8units/heart including fractions, physical response, gates, transition
prepass, lifecycle results, real shared pool drops/history/pickup, Bombite child2
(private4=1,timer23, allocate BEFORE retiring parent), explosion terrain and
other actors. FX must use original16-slot allocator and OAM24-slot ring/scanline
budget, not disappear to fit. OTHER must preserve pots/items/warp semantics.
Source event61 reveals content1A chest, grant at opening, flags and presentation.

Then measure full hero+enemies+FX+draw+IRQ stack/deadline, freeze a fresh game
image with matching187 CAVENEMY assets, package ONE dependency UZE, and resume
normal controller fight/chest from earned181 checkpoint. Later dungeons,
newgame-to-ending, save/reset/power loss, physical SD/SPM timing/video/audio/
controllers/EEPROM/endurance remain incomplete. Do not mark goal complete.

ARCHIVE189 VERIFIED:2184 members/72 exact duplicate hardlinks/2293188 bytes; SHA4757ce885c3c978a27821fe1a3b67ea360920c31413ec717c31556cdc2e6edc7. Parent188 chain required; every member read back;181/180 runtime/source and frozen diagnostics through189 reverified. All own processes terminal. Goal active/unfinished.
