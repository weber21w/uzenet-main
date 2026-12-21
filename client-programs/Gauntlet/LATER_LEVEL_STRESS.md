# Two-player render stress — 2026-11-17

The current 128K cartridge (SHA-256
`b3029609ba66829ab59ce831b9ad2b85305e312612491293fee24f2bb37c8903`)
has repeatable render misses on dense maps when both controllers move
and fire. The earlier level 9 single-controller replay remains a distinct,
less demanding fixture. No production code, budgets, reservations, or ROM
packaging changed in this pass.

Both heroes start at 820 HP. The fixture selects the map, sets the simulation
frame to 64, supplies two potions to the first hero, and drives both controllers
with opposing movement and staggered firing. These are bounded routes, not
an exhaustive search of every class, room and input combination.

| Level | Updates | Initial active enemies | Partial fields | Black fields |
|---:|---:|---:|---:|---:|
| 9 | 400 | 35 | 3 | 0 |
| 30 | 400 | 10 | 0 | 0 |
| 50 | 400 | 38 | 2 | 0 |
| 54 | 320 | 72 | 39 | 0 |
| 68 | 320 | 76 | 46 | 1 |
| 75 | 400 | 24 | 6 | 0 |
| 91 | 320 | 82 | 185 | 10 |
| 99 | 400 | 54 | 27 | 0 |
| 100 | 320 | 79 | 136 | 9 |

The 320-update cases and levels 50/99 use diagonal input. The longer
cases request potions at updates 120 and 260; the shorter cases at 72 and
206. Hardware counters provide partial/black counts; one update can miss
more than one field. The script samples potion inventory for two subsequent
updates because the emulated controller is latched at a field boundary.

The important timing split is between doing work and waiting for the next
field. The level 91 black frame at update 18 had both player shots active.
Its shot checkpoint (reserve 16 scanlines) arrived at sync pulse 217 with
scanout starting at 216; the checkpoint returned without advancing the
published-frame counter. About 352,000 cycles elapsed in that checkpoint,
including scanout wait, so the roughly 499,000 total cycles are not the
amount of game work to optimize. Update 94 on the same route lost a field
before sprite drawing, with roughly 478,900 elapsed cycles in the logic
segment including the blank field. At level 99 update 37, the second hero
composition checkpoint yielded successfully and published a partial field.

The level 91 instruction profiles identify repeated SPI reads, movement
and collision probes (including MoveMask and PlayerObstruction), and tile
stamping as substantial costs before publication. The next pass should
measure reductions there against both level 91 cases, rather than lowering
shot reserves or changing the enemy and projectile budgets.

Reproduce the full level 91 run:

```sh
CUZEBOX_HEADLESS=1 python3 tools/check_level10_render.py \
  --level 91 --players 2 --walk --fire --second-input --diagonal \
  --ticks 320 --initial-frame 64 --potion-update 72 --potion-update 206 \
  --label stress-l91
```

Add `--profile-update 18 --checkpoint-update 18` (or
`--profile-update 94` alone) and use a distinct label for instruction
profiles. Logs and summary are in `build/later-level-stress/`. Raw reports
are under `build/monster-animation/stress-*/`.


## Direction-aware movement optimization

The current normal cartridge uses the same flash mask in MoveMaskForDirection
and ClearDirection. A cardinal request only needs that cardinal bit; a diagonal
request needs the diagonal and its two adjacent cardinals. Other probes
cannot affect the result. Lobbers and reference callers still use the full
mask. Probe order, actor work limits, and shot reservations remain intact.
The build also shortens cached-Y address setup, the wrapped X overlap
calculation, and the panorama stamp's row-address calculation.

| Replay | Before partial / black | After partial / black |
|---|---:|---:|
| Level 91, 320 updates | 185 / 10 | 176 / 10 |
| Level 100, 320 updates | 136 / 9 | 113 / 5 |
| Level 9, original 720-update route | 0 / 0 | 0 / 0 |

All three replays match gameplay hashes and sampled SPI snapshots. Both
potions activate on each stress route. The original level 9 peak drops from
120,499 to 114,879 cycles. On level 91, among the 130 updates with no missed
fields in either build, the maximum fell from 121,726 to 117,760 cycles.
The original failing updates 18 and 94 still produce black fields. At update
94, the candidate reaches the end of game logic before the loss; the black
field now falls in the drawing segment. Treat this as a shift in the
bottleneck, not a solved case.

The real AVR movement benchmark saves 692–3,808 CPU cycles over the old
full mask in 88 sampled dense-list calls. Reference tests cover 38,080
movement cases (including all eight masks across 4,096 centers), 32,768
monster movement cases, 16,384 slime cases, and 139,264 stamp cases. The
unchanged stamp implementation passed 256 actual SPI comparisons in the
first candidate. The final ROM has 6 bytes free. All bundled assets and
save bytes are preserved, and the high-color ROM is unchanged.

Evidence is in `build/128k-deadline-pass/` and the final gameplay traces in
`build/monster-animation/deadline-pass-shared-*/`. The earlier broad-mask
and duplicated-mask trials are superseded by the shared-mask build.

## Cached addresses and handoff follow-up — November 22

The next retained pass shortens bounded cached-actor address calculations,
saves four registers in the hero row frame, and rebuilds the palette in pairs
of entries. All gameplay and sampled SPI state still matches on all three
routes. Level 91 changes from 176 partial / 10 black to 177 / 9: total missed
fields are unchanged, with one black field replaced by a partial field.
Level 100 changes from 113 / 5 to 113 / 4. The original 720-update level 9
route stays at zero misses and its maximum drops from 114879 to 114681.

There are still black fields and long waits. In particular, level 91's largest
elapsed update rises from 986284 to 998296 cycles as publication phase shifts.
The component CPU reductions are proven, but this is not a reduction of every
worst-case update. The next pass must keep tracking both publication counts
and elapsed maxima.

A faster scheduler page-address trial added another partial field on level 91
with no extra black-field reduction, so that change was reverted. The retained
UZE is SHA942c291a4edba6df6fd2aae68c4e07d0ff5e28f0bef1146265d22ad83a1f4e8b,
with eight bytes of flash free. Evidence: build/128k-row-loop/.

## Contact-list and overlap reuse — November 22

The retained follow-up reuses the current cache address when a contact
candidate fails its Y test, instead of remapping the same actor to read its
link. It also keeps the position pointer across the two collision overlap
tests. Actor order and collision rules are unchanged.

| Replay | Previous partial / black | Current partial / black |
|---|---:|---:|
| Level 91, 320 updates | 177 / 9 | 174 / 6 |
| Level 100, 320 updates | 113 / 4 | 106 / 2 |
| Original level 9, 720 updates | 0 / 0 | 0 / 0 |

All gameplay state and sampled full SPI snapshots match. Elapsed maxima fall
998296 ->986137 cycles on level91,975289 ->963494 on level100, and114681
->114122 on level9. These include scanout waits on missed frames. Level91
still has black fields at updates15,92,94,114,132,173; level100 at209,212.

Reference checks cover4096 contact-list cases and15360 collision cases.
192 actual cartridge calls compare results, unchanged cache/SPI state, ABI,
and stack: contact calls save1..257 cycles, obstruction calls0..3, with no
cycle regression in these samples. All32 sprite comparisons and the16166
protected raster/audio/SPI/cache bytes pass. Flash headroom remains8 bytes.

An additional next-link prefetch did not improve these miss counts and cost
six ROM bytes, so it was reverted. Current SHA:
e4e5cc5c97be105501385be6eb4e85aa81b9d25acf0d59c05d2710d97ef85b04.
Evidence: build/128k-collision-pass/, collision-pass-l* replay folders.

## Invariant collision width — November 22

The collision query now calculates its two/three-cell row width once and
reuses it throughout terrain scanning. Bounded nine-bit inputs permit shorter
divide-by-eight calculations. The normal query uses a fourth temporary stack
byte; static SRAM and all scheduling budgets remain unchanged.

| Replay | Previous partial / black | Current partial / black |
|---|---:|---:|
| Level91,320 updates |174 /6 |173 /4 |
| Level100,320 updates |106 /2 |104 /1 |
| Original level9,720 updates |0 /0 |0 /0 |

All gameplay and sampled SPI state matches. Level91's maximum elapsed update
is unchanged at986137 cycles; level100 falls963494 ->961565 and level9
114122 ->113453. Remaining black updates are94,114,131,132 on level91 and209
on level100. There are still misses to address.

15360 retained-C collision cases and192 actual-ROM calls pass; the64 native
obstruction queries save4..120 CPU cycles. The component stack guard changes
137 ->136 with the extra local byte. All32 sprite comparisons and16166 fixed
raster/audio/SPI/cache bytes pass. TAS preprocessed assembly is unchanged.
The current single-file UZE has16 ROM bytes free; its assets/saves are intact.
Evidence: build/128k-overlap-pass/ and overlap-pass-final-l* replay folders.

## Measured repeated-tile copy — November 22

A four-byte group copy in Stamp now clears level91's black field at update94.
The current profile contains ten repeated-reference tile copies there, unlike
the older level9 failures for which this same unroll had previously been
rejected. Each copy saves36 CPU cycles. The smaller two-byte variant was
tested too but did not clear this field.

Level91 remains173 partial fields and drops4 ->3 black fields; its maximum
elapsed update falls986137 ->980101 cycles. Level100 stays104 partial /1 black.
The original720-update level9 route remains miss-free. All gameplay and
sampled SPI snapshots match. Remaining black updates:91:114,131,132;100:209.

The retained unroll costs12 ROM bytes, leaving4 free, with no additional
stack or persistent state.139264 C-reference stamp cases,64 actual SPI
comparisons and32 sprite cases pass. The native SPI sweep selects masks
0/3/12/15; all16 masks are covered by the C/reference fixture. SPI timing,
the16166 protected bytes, assets and saves are unchanged.

Two other candidates were left out: duplicate one-pixel PlayerMotion probes
had no miss-count benefit on these routes; a last-actor MoveMask cache imposed
overhead on166 of174 direction-filtered component calls. Both sources were
restored. The original PlayerMotion reference test remains alongside a new
immutable per-endpoint fixture. Evidence: build/128k-terrain-pass/.
