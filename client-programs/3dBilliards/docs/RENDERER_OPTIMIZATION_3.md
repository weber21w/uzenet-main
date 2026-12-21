# Exact orientation arithmetic optimization preview

This local candidate continues the second optimization preview. It has not been
published by this task. The compatibility ID remains `0x9f9e1acd`.

The AVR fast orientation path now calls a signed 16-by-16 Q13 multiplication
routine. It forms the full signed 32-bit product with four hardware multiply
instructions, then extracts bits 13 through 28. This exactly preserves the
previous expression's negative arithmetic-shift rounding and 16-bit result
wrap. The host C reference remains in place. Only call-clobbered registers
are used; r1 is restored to zero and interrupts remain enabled. The assembly
and shared C source hashes are pinned by `shared-core.json`.

No orientation coefficients, integration order, collision rules, state layout,
input or network messages change. Orientation is part of the shared Ball
record even though this renderer uses flat facets, so numerical equality is
required for crossplay.

The actual AVR helper passed 289 signed boundary pairs and 8,192 pseudorandom
pairs against an independent signed32 product. Together with the existing
Q16 helper/wrapper tests, all 33,537 arithmetic cases passed. Every case checks
the AVR zero register after the call.

Program space falls from 60,552 to 60,354 bytes; static SRAM remains 3,248
bytes. Packaging remains one 61,992-byte padded `.uze` with a 40-byte appended
payload. Standalone SHA-256:
`374cc82ac690d9db178fba12281e30c1c315a1cf04e90f5e0ba5cbeb66f5f608`.

In the same three-second opening-break profile, both versions execute 914
orientation updates. Cycles attributed to the orientation function and its
new Q13 helper fall from 2,977,936 to 1,930,331 (35.2% fewer). This conservative
comparison excludes the old shared multiply routines, which also lose work.
It measures CPU headroom in that workload, not a 35% whole-game speedup.

Completed-frame rates are unchanged from the previous preview: title 18.933/s,
manual camera 17.6/s, and the whole 9.3-second break 18.817/s. Manual camera
view changes remain 9.9/s. All nine one-second break windows advance physics
at 22 Hz. The same complete frames and simulation ticks occur in every window;
this arithmetic pass frees cycles within the existing pacing limits.

Native AVR validation passed all 64 framebuffer pixel oracles, full manual
rotation/wrap, camera state isolation, shot-camera freeze and maximum-power
pacing. Peak redraw remains three video fields. Static 64-byte and main-stack
16-byte margin watches had no hits. The title completes its six-shot demo,
pockets the eight, reracks, and starts clean local and practice games. Host
physics, gameplay, graphics and single-cartridge packaging checks passed.

All measurements use an AVR emulator. This pass does not claim new hardware
or public-WAN validation.

A complete controller-driven seven-shot match against published Uze8Ball
build 8 passed over private real TLS. Every settled Ball and Match record
matched exactly, including the called-eight finish and player-two victory.
No game-state writes were used. The canonical renamed client also passed
`make test`; its program and payload bytes match the tested standalone build.
Only title header bytes 23-24 differ. Canonical cartridge SHA-256:
`ca316624e1a1c0f2bfa6aa8a8e1c97acb5643283444524adff4d8d25135caeb8`.
