# Standing-target strike reach — 22 November 2026

Six ordinary attacks reached one cell farther than their original counterparts,
relative to headbutt range: neck, middle, knee, twirl/web (both pulses), kick and
front/overhead. Their standing/idle boundary now excludes exact weapon/body-edge
equality. Headbutt and decapitation retain their prior boundary. Stored weapons,
strike cadence, damage, scoring and non-standing target rules are preserved.

## Establishing a comparable distance

The original routine 0x2e542 computes absolute actor-X distance; 0x2e5c6 rejects
distance 4 or more, then tests the attack profile's explicit distance list.
The port instead compares a published weapon against facing-specific body boxes.
Directly replacing the port's actor gaps with original gaps would conflict with
its normal four-cell standing separation. This pass compares each maximum reach
with headbutt in the same actor/facing setup. A common coordinate translation
cancels in that comparison; no guessed global origin is substituted.

| Attack | Original extra cells beyond headbutt | Port before | Port now |
| --- | ---: | ---: | ---: |
| Neck | 2 | 3 | 2 |
| Middle | 1 | 2 | 1 |
| Knee | 2 | 3 | 2 |
| Twirl/web, either pulse | 0 | 1 | 0 |
| Kick | 0 | 1 | 0 |
| Headbutt | 0 | 0 | 0 |
| Decapitation | 2 | 2 | 2 |
| Front/overhead | 2 | 3 | 2 |

All 36 attack/actor/facing comparisons now agree. At the port's normal standing
separation, headbutt's maximum is 4 actor cells; neck/knee/front now stop at 6,
middle at 5, web/kick at 4, and decapitation remains 6. Raw-coordinate overlap below
normal separation and full crossing/turning behavior remain separate audits.
This is not certification of a global original-to-port coordinate mapping.

The new FS-UAE matrix calls the original collision routine 324 times: nine active
selectors, both actors/facings, distances0..8, standing target 0. All ranges,
reaction states and point awards agree with the decoded profiles. Ordinary hits
remove one health; the isolated decapitation reaction queues fatal state 9 and
awards 5,000 (its later death path is outside this call). These are controlled
routine probes, not new natural-input replays. The disk/save state are unchanged.
Raw rows and provenance hashes are in data/amiga-standing-strikes.json.

## Implementation and verification

Production filters only equality at the six standing strike boundaries, before
blood/counter writes. An independent expanded oracle uses strict comparisons at
those boundaries. The pose is reloaded only on equality to avoid AVR register
spills. Adjacent sprite-field access has a compile-time layout assertion; local
state IDs use unsigned bytes without changing stored/network fields. The final
handler still has zero local frame bytes and verified interruptible PUSH/POP/RET.

A new linked instruction shape uses a signed branch after SBIW. The auxiliary
AVR test model previously updated C/Z but omitted N/S for ADIW/SBIW; this caused
a false failure while the native CUzeBox cases passed. The model now updates
those flags. The dedicated check covers every 16-bit operand with eight boundary
immediates for both operations, using independent signed arithmetic expectations.
This changes test infrastructure, not the shipped instruction semantics.

- `default/BARBARIN.UZE`: 61,428 flash bytes, 12 free. SHA256 `56c0ff974f0909fce5c66ec0f28ccbd6385afe5409fb0b87210e5d5ef8013a37`.
- `default/BARBCENS.UZE`: 58,798 flash bytes, 2,642 free. SHA256 `1a47135af749fd63bb8147003c5ec3d87ded050210972aa3b0a17c74189be772`.

Both 325,293-byte padded UZEs contain the unchanged 263,341-byte dependency through
PackRom `dependency=`; deployment needs only the chosen UZE. Static SRAM remains 3,634 bytes;
SPI reservation is 130,614 bytes with 458 free; runtime is 11,948 bytes; canonical
state/snapshot remain 133/139 bytes.
The mixer LUT pages and renderer/audio/UART optimizations are preserved.

Final evidence is under build/amiga-nonroll-reach/verified. The before audit is
host/results.json; use verified/relative for the final comparative matrix. The
native strike matrix covers 180 cases per edition at gaps 4..8, including hits,
misses, real health changes and point awards for both actors/facings. Helper
checks add 1,728 standing/idle pose, pulse, range and complete-state-write cases.
Prior roll, guard, landing, attack, music, rendering and network checks are also
included in the final runner. All six groups pass; final-check.json validates
final ROM hashes, original probe values and embedded dependency bytes. The
combined native command reached its tool time limit during music; music.log
records the successful separate continuation. Each edition passes 1,200 music
fields and 128 exact parameter frames with zero SD reads/underruns; observed
stack clearance remains 169 bytes full / 190 censored. Five room checksums pass
with pause and sync; UART/timer/SPI checks retain 19,831/3,640 cases and 18/17
clock spacing. Linked contact checks pass 131,280 cases (65,640 per edition),
with observed 56–453 clocks per call, preserved ABI and unchanged interrupts.
This fixture maximum is not a full-frame worst-case claim. Hardware remains untested.

Remaining work includes non-standing ordinary attack contact matrices, the
behavior below normal separation, crossing/facing, AI and sound mapping/timing.
