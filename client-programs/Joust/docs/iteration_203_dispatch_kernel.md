# Sprite command loop in assembly, local build 74

`kernel/videoMode13/joustProcessSprites.s` replaces the remaining native
ProcessSprites C dispatcher. It preserves command order, the index in scratch
byte zero, the four admitted slot bytes, per-pass blit counter reset and
per-command acquire/draw/commit ordering. It handles the wrapped left-edge
cell index, offsets, all four source banks, low-six-bit frame selection and
the four upper-tile-bit spawn tint choices. The helper calls retain their
normal AVR ABI. Slot publication still happens after drawing completes.

The loop caches the raw tile index with the other command fields before slot
acquisition. The allocator only writes RAM tiles, slot bytes and its counters;
it does not mutate sprite commands. This removes the second command-address
calculation and tile read. The tint branch also omits the former unused flash
coverage-pointer lookup. The loop reads the current command count at each
boundary, including when zero. The four-byte command layout is checked during
native C compilation. No shared kernel or firmware source is changed.

The sprite compositor now uses standalone assembly for command iteration,
destination management, normal pixels and tinted/underlay pixels. Scene
preparation, generation/admission and other rendering interfaces still contain
C. The C compositor remains for host/reference builds. This does not claim all
rendering in the game is assembly.

The actual AVR fixture checks 65,575 dispatcher runs against the former C
implementation: every one of the 65,536 byte-coordinate pairs, initial command
counts 0..38, and count growth/shrinkage at callback boundaries. Mock helpers
validate cell indices, flags, frame/bank/row pointers, offsets, tint choices,
slot pointers and contents, fresh bits and exact acquire/draw/commit order.
Scratch guards and r1 remain intact. The retained C fixture produces the same
cycle totals as the first extraction from build 73. Its mocked helpers isolate
dispatch correctness; the real complete-scene tests decide frame performance.

Six matched scenes pass 3,320 fields with zero pixel differences, sync errors,
compositor overruns, cadence misses, admission-count mismatches or retained-image
failures. Every scene's compositor maximum improves. Worst compositor field:
70,962 to 70,535 cycles; worst preparation field stays 80,993 cycles. Per-scene
preparation maxima have small layout/alignment variations; no preparation work
is deferred or amortized. Stack high-water stays 182 bytes with a 64-byte
untouched guard.

Program is 60,386 bytes, saving 10 and leaving 1,054 application bytes.
ProcessSprites is 272 linked bytes, down from 282. Fixed SRAM including alignment
stays 2,282 bytes: 49 RAM tiles and 246 bytes available stack against the
240-byte requirement. The 187,904-byte packaged ROM keeps the appended sample
audio and four SD score sectors unchanged. Not tested on physical hardware.

Controller GPIO passes 150 patterns at 338 cycles. The paired run passes 123
matching states over 163 steps per console, late join at frame 40 with host
progress preserved and a 58-field transfer, both-seat BACK/QUIT and re-entry,
solo wave-one restart and prediction isolation. Mixed sample/synth audio has
zero UART errors, at most two cycles of line deviation and an intact 48-byte
watched stack guard. Runtime tests use the same final ROM hash.

Evidence: `default/native/iteration203-verification.json` and
`default/native/iteration203-build74`. Local only; public remains build 59.
