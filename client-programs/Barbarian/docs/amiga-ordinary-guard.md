# Ordinary strike ranges against guards — 23 November 2026

Ordinary neck, middle, knee, web and kick contacts now use the original
pose-dependent guard ranges. The first and second web strikes have separate
limits against first high guard. Damage, points and reaction classes stay
unchanged; the correction removes contacts beyond the original boundary.

The reference is the user's original Amiga executable in the private FS-UAE
setup. A fresh isolated collision-routine probe ran 1,960 cases: seven attack
selectors, seven guard/neck targets, both actors/facings, original gaps 0..4 and
health 1/12. All state, health and score results match the decoded original
profiles. In 1,352 miss/block cases the complete 64-byte defender record is
unchanged. These are volatile-RAM function probes, not a new natural-input
full-game replay. Disk/save state and original reference files are preserved.

`tools/audit_ordinary_guard_ranges.py` reproduces the assertions and writes
`data/amiga-ordinary-guard.json`, pinning source/probe/reaction-code hashes.
Original guard body origins normalize to the previously verified headbutt
anchor: original gap zero corresponds to port actor gap four.

The maximum port gaps are:

| Strike | First high | Late high | Held high | Mid prep | Held middle | Mid exit | Neck windup |
|---|---:|---:|---:|---:|---:|---:|---:|
| Neck | 6 | 6 | 7 | 6 | 7 | 6 | 6 |
| Middle | 5 | 5 | 5 | 5 | 6 (block) | 5 | 5 |
| Knee | 6 | 5 | 6 | 5 | 7 | 5 | 5 |
| First web strike | 4 | 4 | 4 | 4 | 4 | 4 | 4 |
| Second web strike | 5 | 4 | 4 | 4 | 4 | 4 | 4 |
| Kick | 4 | 4 | 4 | 4 | Immune | 4 | 4 |
| Headbutt control | 4 | Immune | Immune | Immune | 4 | Immune | Immune |

Neck/middle/knee keep ordinary one-health reactions; web/kick/headbutt keep
knockdown reactions. Point awards remain 125/100/100/100/125/200 respectively.
Held middle guard still blocks the middle strike and ignores kicks. Lethal
ordinary hits retain normal defeat, including in the full-blood edition. The
previous guard decapitation and overhead rules are retained.

`barbarian_contacts.inc` uses five packed trim bytes plus one padding byte. Two
bits select each target group; only the local weapon-tip value is normalized.
Actor coordinates, hurtboxes and canonical state are untouched. The published
attacker picture distinguishes web phases (27/29), preserving the existing
previous/current publication order. Roll-only fields are calculated inside
the roll branch, keeping the routine's local frame at zero. The guarded
prologue/epilogue rewrite preserves 17 saved registers with explicit PUSH/POP;
there is no new IRQ masking, SP IO or helper call in Contact.

Boot verification caught an intermediate five-byte lookup leaving following
AVR functions on odd addresses. The final table is six bytes. The build now
rejects any defined ELF FUNC symbol at an odd address, and the linked contact
test checks its entry alignment. Failed trial UZEs under build/ are diagnostic
and must not be deployed. Only the final default/ files below are release files.

Final verification: `build/amiga-ordinary-guard/verified/final-check.json`.

- 4,312 independent helper cases, with limits/reaction types derived from the
  executed original profiles; active/neutral weapons and complete state writes.
- 159,520 linked AVR contact comparisons across both editions, preserving all
  previous crouch/roll/standing/guard/decap controls, ABI and interrupt behavior.
- 2,304 packaged-game ordinary range cases plus 288 high-guard phase-boundary
  cases. Both actors/facings, health 1/12, both web phases and boundary misses.
  The same-state neck-versus-neck-windup pair is covered by isolated contact
  tests; its separate global duel-clash precheck is not certified by this probe.
- 2,642,784 complete host logic/state/ordered-sound comparisons against the
  expanded per-actor reference. Frozen remake reference files remain untouched.
- Existing native decapitation, overhead, full/public combat/corpse, pause/hash,
  resident assets, timer/UART and 18/17-clock SPI checks.
- Both editions: 128 exact music parameter frames and 1,200 combat fields;
  zero gameplay SD reads/seeks/underruns, unchanged score. Observed stack margin
  147/155 bytes. All 24 effects remain DAC-exact. Controlled music/two-looping-FX
  stress: 1,200 fields, 1,000 renders, 12,070 decoder calls, zero SD/underruns,
  152 bytes observed untouched stack. Only producer controls are seeded and
  existing rollback sound suppression isolates loops; FIFO/SPI media are not
  injected.
- Continuous 262 samples/field, 1,820 clocks/sample; exact sync widths 68/136/774
  and periods 910/1820; five two-console settled checksums, forced pause/resume,
  cancel/disconnect and synchronized pause/quit using the audited network
  emulator. Media tests use the separate native media emulator.

Contact fixtures observe 82..485 clocks, not a full-frame worst-case guarantee.
Flash is 61,070 full / 58,452 public, leaving 370 / 2,988 bytes. Static SRAM
remains 3,654, SPI RAM 129,397 reserved / 1,675 free, canonical state/snapshot
133/139 bytes. Shared assembly placement and continuous audio remain intact.

Each 243,101-byte UZE contains the unchanged 181,149-byte concatenated asset
payload through PackRom dependency= after its header and padded 60 KiB program.
Deploy only the chosen file, retaining its filename:

- `default/BARBARIN.UZE` full:
  `18f6150e15c6c70ad0c9d3fbaf0a687de8a354558f4356e02cfdd15b6a9fa944`
- `default/BARBCENS.UZE` public:
  `0fbd5fefe28f134fca71c533ff7886e239af5d73c6682dfb0155fd446e27b3cd`

No separate runtime data file is required. Hardware listening/scope validation
remains outstanding. This audit does not certify all attack-versus-attack
clashes, overlap/crossing, AI choices or original sound-index/timing mappings.
