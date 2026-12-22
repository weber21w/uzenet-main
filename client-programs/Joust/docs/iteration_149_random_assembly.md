# Iteration 149: ROM RNG and countdown assembly

Local v1 development build 21 adds tools/native_random_avr.S. Four standalone
AVR entry points replace ReturnRandInA, ReturnRandInAWithCarry,
CalculateLevelDifficultyRandomTimer and UpdatePterryRespawnTimer. Portable C
remains the independent comparison oracle and the non-native implementation.

The RNG increments its seed as a byte, reads the actual four ROM table bytes
in reverse order, and chains carry from an initial accumulator of $B0. Its
pointer can cross $B0FF into $B100. All four bytes are loaded before the ADC
chain so pointer arithmetic cannot change carry. Explicit carry inputs are
normalized, and the result still updates Temp68 and the emulated CPU carry.

The difficulty timer preserves the wrapped level subtraction, bit-five carry
into RNG, wrapped difficulty counter, ADC $40 carry chain and high-byte wrap.
The loop tests the decremented counter's high bit directly: an AVR signed
branch after DEC would handle $80 -> $7F differently from the C/6502 path.
Two saved registers hold the loop counter and high byte across the RNG call.

The pterry timer retains the demo $01B0 shortcut without modifying RNG, scratch
or CPU carry. Gameplay uses the difficulty timer's final carry for ROL of the
two scratch bytes, then carries the high rotation into ADC $80 and the final
high-byte ADC. Scratch retains the rotated values before the bias is added.
This routine and the RNG use no saved registers or permanent scratch storage.

## Differential verification

    python3 tools/check_random_assembly.py

Three actual AVR suites pass 8,192 cases each: RNG, difficulty and respawn.
All 1,213 RAM bytes, return values and CPU carry match the portable C routines.
Cases exercise every seed, level and difficulty byte, both incoming carry
states, non-boolean explicit carry, ROM page crossing, wrapped counters and
demo mode. Existing isolated fixtures retain the C RNG through the explicit
JOUST_C_RANDOM_REFERENCE flag, avoiding a dependency on the new assembly when
using their earlier independent C timer paths.

| Fixture | Assembly cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: |
| RNG | 462,848 | 954,368 | 51.5% |
| Difficulty timer | 2,594,816 | 10,110,976 | 74.3% |
| Pterry respawn | 2,558,526 | 9,979,491 | 74.4% |

These are isolated AVR -Os fixture measurements, including routine dispatch
and carry getters. They are not whole-game speedups or production LTO timings.
Evidence: default/native/random-assembly-verification.json.

## Build budget

The normal build packages the appended audio into default/JOUST78.UZE.
Program size is 56,620 bytes, saving 92 versus build 20 and leaving 4,820
application flash bytes. Fixed SRAM remains 2,284 bytes, with 49 RAM tiles and
244 stack bytes (240 required). Distribution remains one 191,702-byte UZE with
the unchanged 129,750-byte audio dependency. No additional RAM tile is claimed.

All 13 rendering scenes pass with zero source/DAC pixel mismatches, no sync
failures, no cadence failures and no compositor overruns. The minimum rendering
stack guard is 49 bytes. Audio runtime passes with both voices and with no BL5,
including the silent-game path (48-byte watched guard, at most two cycles of
line deviation).

The paired test passes 105 matching states, solo wave-one restart, late join
with host progress retained (63 transfer fields), both-seat re-entry and quit.
Both peers have sample audio enabled; UART errors are zero. It uses the fixed
harness which boots both consoles before connecting the host.

Runtime verification and ROM hash are recorded in
default/native/iteration149-verification.json. ROM SHA-256:
887e9b43b99b52977e9b3b7a0a67bade5c240cdf6e26fb7696ad5bce38384405.
Shared firmware is unchanged. This build has not been published or hardware tested.
