# Original-disk attack and animation timing audit

**Historical audit:** the corrections were adopted on22 November2026. See
[the current implementation and validation](amiga-rom-timelines.md).

21 November 2026. Verification only: production logic and both UZE files are
unchanged. This extends the original-disk round-clock audit; it does not yet
replace the remake-derived attack timelines.

## Measured differences

All eight fire-plus-direction inputs were exercised in the supplied 1988 ADF,
in two-player mode with the right fighter idle. Forward walking was also
captured. These are original executable/RAM measurements, independent of the
2012 remake. Times below are consecutive first-phase recurrences while the
same input remains held, including recovery and restarting the move.

| Move, left fighter facing right | Original PAL fields observed | Port logical ticks, held input |
| --- | ---: | ---: |
| Neck, fire + up | 36, 38 | 47 |
| Middle, fire + right | 36, 36 | 47 |
| Knee, fire + down, after initial crouch | 36 | 47 |
| Sword twirl/web, fire + up-left | 28, 29 | 26 |
| Kick, fire + down-right | 29, 29 | 52 |
| Headbutt, fire + up-right | 22, 22, 22 | 39 |
| Decapitation, fire + left, first separated cycle | 50 | 60 |
| Overhead/front, fire + down-left | 36, 36 | 47 |
| Forward walk, right without fire | 29, 29 | 38 |

The port's nominal simulation rate is 50 Hz. Original fields are PAL video
fields; host ticks are not measured AVR wall time or rendered FPS. The host
held-input probe runs the production A input/animation pass, supplies the
normal occupied-state dispatch, and excludes opponents, collision, AI, clock
and renderer work. It therefore measures animation/control cadence, not a
complete match. Initial input delivery latency is excluded in both columns.
These measurements establish different cadence; they are not replacement
constants to paste into the generator. A global speed multiplier is unsuitable:
the web is already faster in the port, while kick/headbutt differ much more.

## Phase-level evidence

The original fighter structure in this saved run has x at +8, current frame
selector at +12, previous selector at +13, script position at +14 and animation
state at +15. The interpreter masks state with 0x7f. State bit7 marks completion
but does not immediately clear the selector/state; a new input may restart it.
Do not compare these state numbers directly with the port's joueurA values.
Frame selectors can also encode gameplay distinctions and need not all mean
unique pictures.

The original interpreter at PC 0x2d576 indexes 41-byte script rows using
`(state & 0x7f) * 41` at A4+0x1637. Its ordinary selector write is at 0x2d7d0;
0xfa..0xff are control opcodes, not ordinary frames. Position changes within
a field can be sampled before a later selector write. Screenshots are delayed
three fields from selector changes to provide additional visual evidence;
the RAM trace is the timing measurement.

Examples from the corrected, separated, fixed-scanline captures:

- Headbutt: selectors50/34/74 at fields6/13/20, again28/35/42 and50/57/64.
  The port isolated state56 uses pose32 at tick0, pose33 at19, pose32 at29,
  then releases at38; held input starts again at39.
- Neck: selectors65/66/67/69/60 at6/14/21/27/34, next first selector42,
  then50/57/64/72 and next first selector80. Port state46 publishes its first
  attack pose at4, next at16, strike at31, recovery at41 and releases at46;
  held input restarts at47.
- Separated decapitation: selectors14/15/16/25/26/69/25 at6/14/20/27/35/42/48;
  next first selector56. X advances from5 to11 during the first cycle. The
  second cycle closes the remaining distance and defeats the opponent; its
  victory interruption must not be used as a normal recovery deadline.
- Walking: selectors1/2/3/51 at6/14/21/28, first selector again35 and64.
  The port restarts its forward walk every38 logical ticks.

The original often advances a phase every7 or8 fields, but main-loop/OS work
can shift a write by a field or more. The fixed-line traces include intermediate
script positions before a later selector write; this is evidence against
assuming each whole game update is instantaneous. The earlier 450-unit timer
trace alone cannot establish attack cadence.

## Reproduction and evidence

Private emulator configuration and user ROM paths remain under
`build/amiga-rom-audit/`; see the previous round-clock report for disk/Kickstart
hashes. Reference: FS-UAE3.1.66, A1200/68020, supplied Kickstart3.0, PAL,
read-only floppy. Saved State1 is restored for each run. Xvfb display:94 is
isolated from the desktop. The `--separate` setup walks left for72 fields and
releases for14 before attack measurement; it does not patch RAM or the disk.

`tools/amiga_console_probe.py` saves 16KiB RAM per field, CIA-A TOD, input,
actor fields, console transcripts and selected screenshots. It rejects short
RAM dumps and checks every adjacent TOD increment equals1. The corrected
sampler aligns each snapshot to PAL scanline100 (100 or101 after instruction
completion), using this configuration's313-line field and measured VPOS.
It avoids UAE's negative absolute-scanline stepping case. Relative file paths
also keep save commands below the debugger's console line limit.

The aligned neck/headbutt/decap/walk runs check both alignment and every field.
Earlier fire-right/down/up-left/down-right/down-left runs each passed the
one-field TOD assertion; their sample scanline drifts, so individual phase
boundaries have a small sampling offset. The earlier fire-up-right run failed
the field assertion and is excluded; aligned-headbutt replaces it. Early idle
and idle2 attempts had truncated console commands and are also excluded.

Examples, with the private Xvfb already running:

```
python3 tools/amiga_console_probe.py --output build/amiga-attacks/aligned-headbutt --frames 72 --keys 'Control_R Up Right' --separate
python3 tools/audit_attack_timing.py
```

`build/amiga-attacks/attack-summary.json` summarizes the12 accepted RAM traces
(962 adjacent field intervals); `port-phases.csv` records isolated state phases,
`port-held.csv` records180 ticks per held input. The generated host probe uses
the current production includes through the existing host harness; it does not
assert agreement with the frozen remake. `evidence.json` records reference,
script and production-ROM hashes. Original RAM addresses are specific to this
saved run, not universal game symbols.

## Remaining accuracy work

Map original selector aliases, control opcodes, collision/guard flags and
sound triggers to the port's semantic poses and hitboxes before changing
individual timelines. Measure release/re-press, interruptions, mirrored
fighters and the initial crouch/neck entry paths. The present two release
fields do not establish complete release behavior. Verify deterministic
nominal deadlines separately from incidental Kick3/A1200 OS/render stalls.
Then update the generation source with an explicit original-disk override,
preserve the frozen remake, and check both actual AVR editions, UzeNet and
memory/timing budgets. Do not rescale the global50Hz clock or the corrected
round timer to compensate for attack differences.

No physical Amiga or Uzebox hardware was tested. No A500/Kick1.3 timing claim,
full combat/AI equivalence, sound-onset certification or new deployment build
is made. Both existing deployment files remain single padded PackRom dependency
UZEs with embedded assets; their hashes match the round-clock checkpoint.
