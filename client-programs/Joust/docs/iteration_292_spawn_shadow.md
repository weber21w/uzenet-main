# Build 162: spawn platform display-list shadow in assembly

The spawned-bird update now uses a generated four-entry flash table mapping
the original display-list addresses to compact RAM. For bird slots 0–9 it
updates the original address shadows, writes the platform and rider bytes
in their original order, updates both bird palette bytes and marks the
display list dirty. The assembler uses the existing packed offsets. The
generator validates that each patch and each indexed array is contiguous.
The C behavior remains in `docs/reference/spawn_shadow_build161.c.txt` and
is still available for portable/reference builds.

The AVR fixture compares all 972 game RAM bytes for each of 2,560 cases:
all ten bird slots and all 256 raw platform selector bytes. The final link
no longer contains the old C packed RAM reader. Test tools use a new
zero-cost absolute ELF symbol for the packed RAM byte count, with a fallback
for archived builds. Simulated hardware and the room wire layout are unchanged.

The native builder now compiles only five units from `src/`: platform
stub, Pterry data, RAM, tables, and tile/sprite view. Removing the other
portable units from the compile list produces a byte-identical build 162
ROM. Those sources remain available as references, build-time data inputs,
or host-test inputs.

Program flash drops 204 bytes to 61,056 (384 free). The build keeps 62 RAM
tiles and 177 bytes of available stack, with the full 176-byte reserve.
CUEX tests use a 16-byte guard. The verification archive records 12,220
video fields on sampled and synthesized audio, gameplay replay, paired
play, attract, audio, and both offline builds.

Evidence: `default/native/iteration292-verification.json` and
`default/native/iteration292-build162/`. Both online peers need build 162.
Distribute only the padded `default/JOUST78.UZE` with embedded assets.
Nothing published. More production C remains to be converted.
