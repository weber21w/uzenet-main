# Player-projectile update in assembly

## Single-player lifetime correction (2026-10-28)

The original 64-update timeout described below is no longer used in single
player. NES `$b0f7-$b113` releases the player's shot on viewport exit, before
the grid-intersection collision bypass. Until then the one shot slot stays
occupied, including when its previous arbitrary timer would have reached zero.
Hero and enemy shots now share that viewport predicate in assembly. Co-op's
existing world-range/timed-shot policy is unchanged.

The change fits in 61,438 application bytes with 3,895 static SRAM bytes.
Reusing the spawn pointer, sharing directional delta decoding and sign extension,
and sharing viewport clipping recovered the cost without lowering any limits.

Validation: `tools/check_hero_shot_lifetime.py` reproduces premature expiry in
the preceding UZE and checks six corrected cases against original NES
instructions. The 32,768 shot-update and 2,048 enemy-projectile component cases
pass in each build mode; all 16,184 protected raster/mixer bytes are unchanged.
Reports are in `build/fire-overlap`. No full TAS replay was run for this change.

The reported elf/ghost overlap failure on level 10 is not yet reproduced.
Live traces around the lower ghost generator show ghosts approaching,
overlapping and taking damage, including with the elf at odd pixel coordinates.
The odd-coordinate collision probe also found extra-hit differences caused by
shot spawn precision; those have not been changed in this pass. Neither result
establishes that the reported no-damage situation is fixed.

## Original assembly conversion

Both builds now use `shots-tick.S`. The previous C implementation is retained
in `shots-tick.inc` behind `GAUNTLET_C_REFERENCE` for comparison. No projectile
limits, collision rules, damage, lifetimes, work limits or ricochet rules change.

The routine returns immediately when both shot slots are inactive. Active
updates retain the shot pointer and coordinates in registers, read single SPI
bytes directly instead of through C stack buffers, and share coordinate helpers.
It saves twelve registers and has no local frame, versus eighteen saved
registers and four local bytes in the previous compiled C function.

The original order remains: hero/equipment selection, lifetime decrement,
movement bounds, hero-specific grid gate, terrain/object reads, contact lookup,
interaction-work gate, damage dispatch and optional reflection. The reflection
path reads the object's Y before X, matching the prior compiler's argument
evaluation order. Stun tiles still permit shots. The second shot sees any
gameplay changes made by the first shot.

## Memory

| Build | Before | After | Saved | Remaining |
| --- | ---: | ---: | ---: | ---: |
| Normal BL5 | 61,376 | 61,218 | 158 | 222 of 61,440 |
| TAS/password/diagnostics | 65,330 | 65,170 | 160 | 366 of 65,536 |

Normal static SRAM remains 3,915 bytes, leaving 181 for stack. TAS static SRAM
remains 3,901 bytes, leaving 195 for stack. The single-file normal UZE remains
587,776 bytes, with the same ten embedded asset containers and 128 KiB SPI use.

## Focused validation and cycles

- `tools/check_shots_tick.py`: 32,768 AVR assembly/C cases per mode, comparing
  complete ordered SPI-read addresses, interaction arguments and shot state.
  Cases include all heroes, both slots, coordinate boundaries, expiry, equipment,
  collision gates, all impact results, ricochets and diagnostic counter wrap.
- `tools/check_shots_tick_native.py`: 44 real-helper cases per mode match the
  preceding firmware, including serialized state and complete 128 KiB SPI RAM
  hashes. It checks preserved registers, the zero register and stack guards.
- `tools/check_fixed_raster.py build/player-shots-asm/before/default`: all
  16,222 protected raster/mixer/SPI bytes pass, allowing relocation operands.

Normal call-cycle measurements with interrupts disabled:

| Scenario | Before | After | Saved |
| --- | ---: | ---: | ---: |
| Both shots inactive | 160 | 14 | 146 |
| Both expire | 259 | 182 | 77 |
| Free flight | 993-1,001 | 824-830 | 167-173 |
| Out of bounds | 341 | 304 | 37 |
| Plain wall | 1,053-1,061 | 842-848 | 209-215 |
| Wall ricochet | 2,109-2,117 | 1,866-1,872 | 241-247 |
| Enemy hit | 3,005-3,011 | 2,819-2,827 | 182-188 |

Every sampled normal path is faster by 37-247 cycles; TAS samples save 37-253.
The native fixture's minimum untouched stack guard increases from 123 to 133
bytes normal, and from 129 to 139 TAS. These are local measurements, not a
whole-game worst-case stack guarantee or a claim that frame misses are gone.

Reports, individual samples and the normal baseline are under
`build/player-shots-asm`. The TAS comparison uses the preceding slime pass's
archived call fixture under `build/slime-asm/tas`. All runs reuse the existing
`default/cuzebox.exe`. No full TAS replay or two-player frame benchmark was
rerun for this conversion.
