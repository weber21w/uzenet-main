# Native default projectile entry

The `native-ai-zap` development project adds MKDRONE's `d_zap` leaf to the
existing native AI prototype. It reuses the port's caster, forming-object,
projectile, collision, reaction, sound and renderer code. It adds no graphics,
audio, runtime data or SRAM. This remains an oversized development build.

The original `is_throwing_allowed` admits native difficulty 2 and above.
Below 2, `diff_no_zap` chooses low kick at a strict distance below
`SCX(0x48)` = 57, otherwise stalk-close. The current frontend uses native
column 4; the existing difficulty adapter's columns 2/4/7 all permit throwing.
The binding does not claim to expose all ten original difficulty columns.

`ochar_zaps` selects the following source primitive arguments. These are
original zap IDs, distinct from the reused engine's projectile catalogue IDs.

| Fighter | Source zap ID | Existing cast |
| --- | --- | --- |
| Kano | 0x00 | Knife |
| Sub-Zero | 0x0c | Forward ice |
| Sonya | 0x01 | Ring |
| Liu Kang | 0x17 | Low fireball |
| Sektor | 0x09 | Straight rocket |
| Cyrax | 0x0b | Net |
| Stryker | 0x1a | Low grenade |
| Smoke | 0x1e | Spear |

Liu's low fireball uses existing strike kind 12. Stryker's low grenade uses
kind 0. The other six fighters use their ordinary kind 0 cast. This selection
requires no missing UMK3 move-command or expanded combo table.

`do_zap` transfers directly to its projectile primitive. It does not add an
idle delay, pad input sequence, beware roll or per-field winner query. The
binding uses the existing cast process and holds a CPU ownership marker in
the already allocated entry byte. Ground-pose advancement excludes that
marker, so the caster retains its normal native animation clock. Source-owned
casting continues through an injected winner flag; the global mechanics gate
admits that continuation. The completed cast enters NORMAL on its existing
return wake. Incoming reactions cancel ownership while released projectiles
keep their existing independent visits.

This is a bounded binding. Entry with an older own projectile/impact, an
existing own Sub-Zero clone, or an airborne actor remains explicitly unbound.
Multiple original projectile processes, complete winner-transfer routines,
other CPU leaves and full natural-match behavior are separate work. The
existing round controller can also initiate winner setup independently; an
injected winner-flag fixture is not proof of complete original round ordering.

`test_source_cpu_zap.py` executes the original default-dispatch bodies and
table over 676 cases: supported IDs and ordered queries, scaled easy fallback,
and absent-character entries. Its only syntax adaptation removes the old
compiler's cast lvalue on an explicitly 16-bit destination; the comparison
cast remains. It establishes primitive selection, not projectile physics.

`check_cpu_zap.py` compares every caster picture, release field and return
wake with the independently exported supplied-heap scripts. The 83-case full
fixture covers all eight fighters, both directions and process visit orders,
incoming reactions before/after release, unchanged RNG and full fractional X,
injected winner flags, and explicit unbound contexts. Entries and a high,
remote frozen target are injected to isolate casting. A test-only assumption
that all projectile IDs equal fighter+1 was corrected: net, grenade and spear
have dedicated catalogue slots. The runtime did not change for that correction.

The source suite must select the candidate explicitly:

```sh
UMK3_CHECK_ASSETS=build/candidate UMK3_CPU_RNG_SANITIZE=1 python3 -m unittest discover -s tools -p 'test_*.py'
```

Deployment still requires a fitting single padded `.uze` containing the full
concatenated payload through packrom `dependency=`. Diagnostic split inputs
are internal test artifacts and must not be published.
