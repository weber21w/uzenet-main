# Foreground audio/HUD assembly and collision-loop inlining

The default build now uses assembly for per-frame audio orchestration and the
HUD cache/update tail. Two busy collision routines also inline their cache
address calculation. Gameplay rules, actor/projectile limits, scheduler work
limits, SPI timing and the raster are unchanged.

Flash moves from **61,412 to 61,406 bytes**, a net saving of **six bytes**,
leaving **34 free**. Static SRAM remains **3,883 bytes**, with the same
**213-byte stack reserve**. The packaged UZE remains **604,672 bytes** and
contains the same nine assets.

## Audio update

`GameAudioTick` now lives in hot-orchestration.S for default builds. Waiting
music records and paused screens allocate no music-reader frame. Only an
actual record decode calls the private helper that allocates the existing
19-byte stack buffer. It saves only the two-byte base and Y, and handles
carry into the SPI bank byte exactly as the C path does.

Music introductions, terminators, loop pointers, duration wrap, effect
priority/waits, speech pause and channel-commit order retain their reference
rules. GameMusicDecode, GameEffectDecode and GameAudioApply are shared.
GameAudioStart, GameSound and GameHurtVoice retain byte-identical default
input sections. No mixer ISR or interrupt masking changes were introduced.
Compile-time checks pin the three stream bases used by assembly.

Nine interrupt-free calls through the actual firmware, SPI driver and channel
commit routines reproduce the prior audio state and preserve the return ABI:

| Audio path | Cycles saved per call |
| --- | ---: |
| Waiting / paused | 67 |
| Waiting with speech / letter effect | 63 / 65 |
| Ordinary music decode / loop | 25 / 32 |
| Title / menu decode | 23 / 23 |
| Address carry into next SPI bank | 25 |

These calls include a common four-cycle fixture RET in both measurements.
They are instruction-cycle comparisons with interrupts disabled, not a
claim about whole-frame speed. The isolated minimum stack guard is 136 bytes
for both builds; common waiting calls now use less stack, while the decode
case still defines the peak of this fixture.

## HUD orchestration

`HudUpdate` replaces the C tail of PlayerSpritesDraw. It handles notice expiry,
cache comparison, changed-HUD rendering and pair-LUT publication. The cached
path has no saved-register frame. Changed health and treasure snapshots use
four temporary stack bytes across RenderCheckpoint/HudDraw, then update the
cache. Inventory is read at the original post-render point. Keys above fifteen
still force redraw, preserving the C word comparison rather than incorrectly
truncating it to a byte.

The HUD conversion is an assembly migration and preserves ownership of data
across a possible display handoff. It does not make forced-redraw composition
faster by itself: the final sixteen pixel fixtures average about 9.3 additional
cycles. The complete benchmark improves because audio and collision work fall.
All sprite/HUD pixels and packed cell descriptors remain identical.

## Collision loops

MoveMask and PlayerObstruction are among the busiest sized foreground functions
in the level-9 profile. Their candidate loops called a tiny cache mapper for
both cached Y and next-link access. Default builds inline exactly the same
mapping instructions at four hot call sites; each access saves the seven
cycles of RCALL plus RET. PlayerObstruction's now-unused private mapper is
omitted in default builds. No layout assumptions, read suppression or new
collision heuristics are needed. The original calls/mappers remain in TAS
builds, with byte-identical input sections.

## Paired gameplay measurement

The level-9 fixture uses two players walking/firing for sixty updates, with the
initial simulation frame pinned to 64:

| Measurement | Before | After |
| --- | ---: | ---: |
| Average elapsed update cycles | 109,004.52 | 107,797.30 |
| Maximum elapsed update cycles | 504,517 | 504,514 |
| Partial frame misses | 3 | 3 |
| Black frames | 0 | 0 |

Average elapsed update time falls by **1,207.22 cycles (1.11%)**. Measurements
include video/audio interrupts and display-handoff waits. The worst frame and
miss count are essentially unchanged; this pass does not make the crowded
workload meet every deadline. Partial handoffs continue to count as misses.

## Verification

- 65,536 AVR audio cases match the retained C update, including ordered SPI
  reads/calls, speech/paused paths, music-loop/bank carry and effect states.
- 16,384 AVR HUD cases match the retained C tail, including mutations during
  mock handoffs/draws that verify snapshot ownership and post-draw inventory.
- Nine real-firmware audio cases match music/effect and channel state, preserve
  C callee registers/r1/SP and leave interrupt enable unchanged.
- 15,360 collision-cull cases cover all kind/cached-Y bytes, signed boundaries,
  ordered actor lists and diagonal ties. 4,096 perimeter scan cases plus 192
  occupancy and 1,024 bump-dispatch cases retain their reference effects.
- All 52 gameplay fields and actor/NES/projectile hashes match across sixty
  paired updates, with two complete 128 KiB SPI snapshots.
- Sixteen final composed-pixel cases match both player counts, all fine offsets,
  hero poses, arrows, enemy shots, distinct hurt colours and HUD descriptors.
- Four protected TAS audio/collision sections are byte-identical, including
  GameAudioTick, GameAudioStart, MoveMask and PlayerObstruction. Fifteen raw
  TAS shell/loader/render sections also remain byte-identical.
- Firmware CRC and all nine embedded assets verify. No level/asset decoder was
  changed, so the full 354-image reconstruction suite was not repeated.

No full TAS movie, live network pair or physical hardware run was performed.
Every emulator fixture reused default/cuzebox.exe. No executable copies were
created and no unrelated emulator processes were stopped. The build remains
local; uzenet.us is unchanged.

Reports and saved baseline: `build/hot-asm/`.
Primary checks: tools/check_hot_orchestration.py,
tools/check_hot_audio_emulator.py, tools/check_hot_tas.py.
Summary: tools/report_hot_asm.py.

UZE SHA-256:
`09e2f418a8b1786b9f241c0ac7470008b8d8eb992dedd2aa1f5973492b22a013`.
