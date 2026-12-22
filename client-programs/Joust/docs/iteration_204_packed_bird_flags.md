# Packed object flags, local build 75

Five arrays now share one byte per object in the native profile. Alive,
airborne and platform-skip use bits 0, 1 and 2. Facing uses bits 3..4 and skid
direction bits 5..6. The two-bit fields preserve zero, +1 and -1; bit 7 is
reserved and preserved by writes. Invulnerability remains a byte countdown.
Position fractions, velocities, animation timers and bird state codes retain
their precision and values.

The common allocation covers all 25 objects, including pterodactyl and egg
direction/air state, avoiding a bird/non-bird branch on each access. The original
array extents total 80 bytes; 25 flag bytes save 55. Seven padding bytes keep
the Room state plus carry and frame number divisible into 16-byte packets.
Gameplay RAM therefore shrinks from 1,213 to 1,165 bytes, a net 48-byte saving.
The join payload shrinks from 1,216 to 1,168 bytes. The compatibility ID is 75;
version remains v1 development. Shared firmware and kernel sources are unchanged.

The native default now fits 50 RAM tiles instead of 49. Fixed SRAM including
alignment falls from 2,282 to 2,234 bytes. After spending 32 bytes on the extra
tile, available stack grows from 246 to 262 bytes (240 required). Program is
60,672 bytes, 286 more than build 74, leaving 768 application bytes. The full
187,904-byte UZE retains the same appended sample audio and four score sectors.

C accessors preserve original addresses and cross-array aliases. Semantic view
readers use bounded object accessors; generic readers retain checked address
translation. Assembly load/store macros select fields at assembly time and
preserve the other packed bits, source registers and Z during stores; r0 and
the AVR T flag are scratch. The original software game carry remains separate.
Hatching, hunter turns, landing, prediction loading, initialization and skid
sound checks all use the packed representation. Fresh slot publication order
is unchanged.

The C parity test found an existing view alias: pterodactyl indices beyond the
invulnerability array read the first birds' skid bytes. This remains observable
through the original-address accessor rather than reading across a removed gap.
New-game initialization clears the same 71 contiguous bytes and only the alive
bits of the first two flag bytes, preserving the other flags until their normal
initialization. The seven padding bytes are cleared by ColdInit.

The first implementation made scene preparation slower. Hot object reads were
specialized, then dynamic scenery reads received a standalone AVR leaf getter.
It shares the checked region table, starts at the relevant scenery/lava group
and returns the byte directly, with no new cache, state buffer or setup tick.
This avoids repeated generic flag probes and unrelated RAM-region scans.

Across the six scenes used for build 74, worst complete preparation falls from
80,993 to 71,307 cycles. Two additional matched dense/battle scenes broaden the
corpus to eight scenes and 3,920 video fields. In that broader corpus, worst
preparation falls from 105,343 to 98,507 cycles, and worst compositor field from
70,535 to 70,275. Individual maxima vary with code layout and the additional
tile; not every compositor scene gets faster. The battle's isolated logic tick
increases from 34,118 to 35,089 cycles due to flag accesses, while its complete
preparation field improves by 6,836. No work is amortized into a heavy setup tick.

All eight scenes pass with zero source/DAC pixel differences, sync errors,
compositor overruns, cadence misses, admission-count mismatches or retained-image
failures. The six-scene suite has stack high-water 182 and untouched guard 80;
the broader battle case reaches 185 with guard 77, compared with 183/63 before.

Validation also includes:

- 49,920 actual AVR flag cases, every raw neighboring byte pattern, legal value
  and supported object slot; C and assembly agree and preserve other fields,
  the reserved bit, untouched RAM and r1.
- 2,624 actual AVR scenery reads against direct RAM, with no writes.
- 19,200 canonical gameplay/view frames across 16 scenarios, all difficulties,
  one/two players and late waves, identical to unpacked C.
- 384 real AVR Frame updates from 96 live snapshots, comparing all 1,213 original
  canonical bytes and the software carry with the build-74 ROM. No differences.
- 17,920 allocator/publication cases with a real 50-tile limit, including
  allocation/reuse of index 49, exhaustion, clipping, guards and real kernel copy.
- 150 controller GPIO cases, eight clocks and 338 cycles.
- 123 matched multiplayer states, 163 steps each, late join at step 40 with host
  progress preserved, a 57-field transfer, both-seat BACK/QUIT/re-entry, solo
  wave-one restart and preview isolation. Mixed sample/synth audio has no UART
  errors, at most two cycles of line deviation and an intact 48-byte watched guard.

Generated headers and the translator retain an unpacked selection for the older
AVR oracle fixtures. Landing/bounce passes 16,384 cases and cold/new-game
initialization 2,176 cases with canonical 1,213-byte images. The initialization
checker now accepts an emulator-source path instead of requiring an obsolete
local emulator checkout. Runtime evidence uses the same final ROM hash. Physical
hardware has not been tested. Evidence is in default/native/iteration204-build75
and default/native/iteration204-verification.json. Local only; public remains 59.
