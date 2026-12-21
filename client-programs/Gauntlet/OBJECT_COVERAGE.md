# Objects outside the supplied TAS coverage

This is an implementation and verification ledger, not a claim of complete
NES equivalence. The supplied TAS does not reach the dragon. Separate original
ROM captures in `build/tas/ending/` provide boss and ending evidence. Numbered
level 100 (internal 99) contains the dragon and remains playable; the extra
attract layout (internal 100) is not a required gameplay room.

## Implemented

| Family | Native behavior and presentation |
| --- | --- |
| Strong grunt 23 and generators 43-45 | Movement, contact, damage, child strength, generator downgrades and artwork reservations |
| Slime 25 | Existing movement/contact plus original sprite frames and a separate green overlay palette |
| Dragon heads 27 | Three actors, dormant/wake/aim/fire/idle phases, original directions and offsets, 16x24 composition, vulnerability windows, potion reset and shot cleanup |
| Dragon shots | Fractional positions and original aim division; six native shots as requested |
| Neck 60 and tail 72 | Background body pieces, four-state two-metatile tail animation, gradual removal after the three heads die |
| Shot-power pickup 75 | Permanent shot-power bit and original sprite artwork, including revealed objects |
| Temporary pickups 54-59 | Invisibility, repellent, ricochet, retained unused original bit, limited piercing shots, temporary invulnerability, per-player state and timers |
| Poison 70 | Temporary health/steering effect and original cue; ignored during invulnerability |
| Orb 63 | Consumes the object, sets NES `$c5` bit 5 and plays its original cue |
| Projectile interactions | Original interception/damage/super-resistance properties, destructible contents, piercing, reflection and shot-triggered potions |
| Final exit | Exit animation, castle scene, scrolling original victory story, ending music and return to title after a fresh Start press |

Kind 57's bit is retained although the traced ROM has no consumer. Static kinds
2, 60 and 71 do not acquire invented enemy AI. Revealed kind 71 has the same
passable terrain classification as its exported form. Keys and potions are
consumed at or above their ten-item cap, as previously verified.

Special sprites use the original seven-entry list, including reuse of removed
entries when another object is revealed. Heads use opacity masks over twelve
possible destination cells. Composition retains the 26-tile world overlay
limit. Special colors quantize to the nearest available nontransparent color
if the room and both heroes exhaust the shared 16-color pool.

## Evidence

- `tools/check_missing_gameplay.py`: 66 head state/aim/firing cases against
  original 6502 execution, 32 damage/reset phases, 24 pixel-transform cases,
  72 per-player effect/health cases and 288 sound records across 17 cues.
- `tools/check_completion.py`: real packaged BL5 loading and visible boss room;
  180 normal updates after explicitly waking the heads, reaching six live shots
  and 33 state combinations; forced head defeat, body cleanup, actual exit
  collision, ending music and return to title. This is not a controller-played
  complete boss fight.
- `tools/check_projectile_impact.py`: 7,296 AVR assembly versus retained C
  dispatch cases, including static objects, equipment and both heroes.
- `tools/check_fireball_tick.py`: 2,048 ten-slot assembly/reference cases per
  build mode (normal and TAS), including dragon fractions, contacts, two
  players and diagnostic/voice ordering.
- `tools/check_teleporter_phases.py`: 69 original-ROM cases per build mode,
  including all phases, ray obstacles, shot allocation and potion effects.
- `tools/check_slime_asm.py`: 16,384 assembly/C comparisons per mode, covering
  every state byte and ordered helper side effects. See `SLIME_ASM.md`.
- `tools/check_slime_native.py`: 240 original-ROM cases in each build mode,
  using real engine helpers and checking the AVR calling convention.
- `tools/check_shots_tick.py`: 32,768 player-projectile comparisons per mode;
  `tools/check_shots_tick_native.py`: 44 real-helper comparisons per mode,
  including full SPI RAM hashes. See `PLAYER_SHOTS_ASM.md`.
- `tools/check_missing_assets_native.py`: all 128 initial-state entries, all
  256 shot-property lookups, six SPI copy boundaries, nineteen revealed-object
  constructors and protection of neighboring sound streams.
- Existing movement/pursuit, lobber, sprite-slot and row-composition fixtures
  cover the assembly changes separately. No full TAS replay or fresh
  two-player timing benchmark was run for this pass.

## Presentation follow-up (2026-10-29)

The ending now scrolls the complete original ROM story one pixel per accepted
display frame. Four encoded pixel phases live in ENDING.DAT and SPI RAM; the
assembly copy routine uses the existing 31-byte HUD scratch row. It does not
add permanent SRAM or touch the gameplay scheduler. The original castle image,
score and Start-to-title prompt remain. Returning to title shares the existing
Quit/attract session cleanup, including network reset.

`tools/check_presentation.py` passes 72 modal clock/input cases and fifteen
marquee positions, including every pixel phase and wraparound, on AVR.
`tools/check_completion.py` passes real BL5 loading, forced head defeat,
body cleanup, final exit, ending music and Start-to-title. The protected
16,166 renderer/mixer/SPI bytes still match the previous build (relocations
excepted). Current application flash is 61,426 bytes and static SRAM 3,902.

## Remaining differences and work

- The ending uses the original scrolling story with a port-specific continuous
  loop and Start prompt. The captured NES sequence also pauses on victory and
  password rows. That timing/password presentation is not reproduced. The
  earlier claim of a separate walking ending/credits roll was unsupported:
  the extended capture shows the same castle art repeating its story.
- Dragon death now includes the original explosion sequence; see the verified
  presentation update below.
- Orb panels and clue glyphs are present; portrait mouth animation and speech
  remain unfinished.
- Complete generated-family artwork and every hidden-content combination
  remain a separate audit. Component tests do not establish all-room completion
  or every two-player interaction.
- TAS reference sources remain. The loose-file/password/diagnostic build now
  fits physical flash at 65,170 bytes; the normal BL5 build uses 61,432 bytes.
  The earlier flash-recovery build's short replay through update 300 matches,
  including the first level transition. A full replay of these changes remains outstanding; timing
  misses were allowed and recorded in this behavior check.

## Storage and pause ownership

The normal build remains compatible with 128 KiB SPI RAM. `ENDING.DAT` is
embedded in the single UZE alongside the other ten asset containers.
The 2,137-byte special-art/sound bank moves from pack offset 103424 to runtime
117746 before speech replaces the captured CHR dump. Its palette maps occupy
119883-119894; GUI cues occupy 119895-119994, before snapshot state at 120000.

The 128 initial-state bytes use unused NES queue/stack payload at `$0190..$01ff`
and `$0168..$0177`. They do not overwrite OAM, which already holds sound cues.
Alternate monster CHR occupies 127258-129305. Default pause loading stages its
93-byte map at 129306 and reconstructs the world display on resume, rather
than backing up video over that CHR bank. Three real pause/resume cycles verify
full black before tileset changes and preserve alternate CHR and HUD font.

Generated wrapped audio mixers now relocate `ApuNoiseLfsr+1` symbolically.
Their captured numeric address could overwrite unrelated state when the linker
moved SRAM variables. The generator now rejects unresolved SRAM operands.


## Original orb clues and dragon explosions — packaged October 29

The user selected the original password clue display for the normal save-slot
build. The implementation now retains both password keys even with password
entry/encoding disabled. Keys are initialized by character selection, included
in shared state, and stored in the 22-byte save payload. The original orb panels
have six player/eligibility variants, eight clue positions, all 32 glyphs, and
the original scrolling taunt. `tools/check_orb_clues.py` passes 1,536 cases against
6502 execution of the ROM's panel routine. Portrait mouth animation and speech
are not yet reproduced.

Dragon death art/events are extracted from the original bank-12 routine: 19
births over 126 fields, seven poses using five distinct frames, up to eight
simultaneous explosions. Assets reuse the boss room's unused slime region;
no additional SPI allocation is required. The implementation freezes gameplay
during this sequence and resumes cleanup afterward. Cleanup explicitly reloads
and flushes the actor cache: the explosion renderer borrows that storage.
The expanded AVR timeline/entry/cleanup fixture passes 2,434 checks. The actual-cartridge completion
check verifies 126 frozen simulation fields, body removal, final exit, ending
music, and return to the title. Screenshots capture four points in the burst
sequence. This fixture forces defeated heads after exercising their attack
scheduler; it is not a complete natural boss-fight playthrough.

The assembly pause loader passes 4,272 successful-transfer/error-path checks
in `tests/pause_loader_test.c` on the ATmega644 simulator. The expanded save
storage suite passes 12,103 checks. All 354 compressed level packs round-trip,
and the protected 16,166 raster/mixer/SPI bytes are unchanged.

The normal Uzenet cartridge now fits **61,398 / 61,440 flash bytes**, with
**3,903 static SRAM bytes** and 193 bytes available for the stack. Matching ELF,
binary, symbols and single-file UZE are in `default/`; the UZE is 650,752 bytes,
SHA-256 `c40e4cf099c4896cc78be6ad23dea7082db5dd0798512beb8b56047922875ac7`.
It has not been published. Application flash headroom is 42 bytes.

The original clue keys survive real save/write/process-restart tests for all
three slots, including local co-op. All six native orb panels and eligible
players' glyph writes pass. The ending marquee and modal clock suite passes
72 clock cases and 15 scroll positions. A local Uzenet service test joins a
second cartridge and matches 100 shared updates; it is not public-server or
hardware validation. No full TAS replay was run in this pass.

Evidence: `build/dragon-finish/summary.json`,
`build/missing-gameplay/completion/report.json`, and the focused checks recorded
in `DEADLINE_OPTIMIZATION.md`.

The subsequent shared shot-slot scan reads active flags only. All 64 pool
patterns across three dragon firing phases match the prior cartridge; the
four-slot demon/wizard allocation checks also pass. See
`build/dragon-slots/summary.json` for component cycle savings and current hash.

The following demon/wizard frame reduction preserves all 576 expanded shot
allocation cases, saves 23–26 cycles and five stack bytes per call, and leaves
22 flash bytes free. Current artifact: `build/enemy-shot-frame/summary.json`.

The lobber reader subsequently dropped four saved registers with identical
read order and record bytes. Its 65,536 C-reference cases and 160 actual-SPI
cases pass; each lobber read saves 16 cycles and four stack bytes. The TAS
reader section is unchanged. Current artifact: `build/lobber-read-frame/summary.json`.
