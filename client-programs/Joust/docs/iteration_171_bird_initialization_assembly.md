# Iteration 171: bird initialization and spawn AI/timer assembly

Local v1 development build 42. Public build 36 remains unchanged.

`tools/native_bird_init_avr.S` replaces SpawnNewBird and seven pure spawn
helpers: progression, turn-timer bucket/index, AI-timer bucket/low/high bytes
and initial AI mode. Portable C remains the oracle and is excluded from the
native runtime for these functions. Renderer, kernel and audio source are
unchanged from build 41; the packing comparison was not enabled in the ROM.

Initialization preserves object clear/store order, initial direction, animation,
born state/countdown, AI mode, progression scratch, invalid-type sentinels,
turn-timer RNG and AI timers. Object arrays use checked compact offsets for
all ten bird slots. The builder rejects a direct span crossing a compact-RAM
gap. Slot 10 is outside the bird-slot contract; one original array crosses
an unmapped compact-RAM gap there, so it is not treated as a valid bird input.

Level clamping happens before halving. Difficulty addition wraps as an unsigned
byte before bucket saturation, including invalid/high input values. Player
mounts retain the $ff turn-index sentinel but use table entry zero for the
otherwise unused turn timer. RNG receives explicit carry zero. The timer index
is saved before that callback, while level/difficulty are read again afterward.
The local low/high timer addition never overwrites emulated CPU carry.

The native initialization shares calculated indices and writes object bytes
directly through a saved base pointer. There is no new permanent scratch RAM.

## Comparison and performance

The fixture extracts exact retained helper/initialization/RNG C bodies. It
compares all 1,213 RAM bytes and carry, all seven scalar results, and a trace of
object/global state visible immediately before RNG. The RNG wrapper can mutate
level, difficulty, type, stored turn index, scratch and carry, while clobbering
AVR call-clobbered registers. This checks saved locals and fresh post-call reads.

90,112 cases pass with zero mismatches:

- 65,536 combinations covering every byte-valued level/difficulty pair.
- 4,096 AI-mode cases covering every level, all four difficulties and three
  valid bird types plus an invalid type.
- 16,384 complete initializations with independent C/native RNG, all ten bird
  slots, valid/random inputs, callback traces and mutations.
- 4,096 additional full initializations with the same existing native RNG on
  both sides, without callback instrumentation, to isolate this conversion.

The final isolated initialization fixture takes 1,447,532 ASM cycles versus
2,401,084 C cycles: 39.7% fewer. This includes the shared RNG and translated RAM
access, not a whole-game speedup. The heavily traced initialization fixture
shows only 2.2% because callback instrumentation dominates its runtime.

The seven-helper batches individually cost 55.1%/53.8% more cycles than their C
counterparts: the C compiler can inline/share repeated pure expressions across
that batch, while each public assembly entry is called separately. This is
not the production calling pattern. Full native initialization shares work;
unreferenced public helpers are removed by linker garbage collection. No claim
is made that every standalone scalar call is faster.

## Budget and actual-ROM checks

Program: 55,254 / 61,440 bytes, 720 less than build 41, leaving 6,186 bytes.
Fixed SRAM remains 2,284 bytes. There are still 49 RAM tiles and 244 stack bytes,
with the 240-byte minimum reserve unchanged. No additional RAM tile is claimed.
UZE remains 185,756 bytes, including the unchanged 123,804-byte sound image at
offset 61,952. Both arcade samples and synthesized fallback remain available.

All 13 rendering scenes pass separately with SPI and synthesized audio: source
pixels, exact 60 Hz cadence, sync, image hold, tile admission, stack guard and
compositor deadlines. Actual-ROM audio checks pass normal SPI playback, no BL5,
no SPI RAM and corrupt sample data. Paired networking uses SPI audio on one
console and synthesis on the other to check late join, solo restart, re-entry,
quit and matching complete game states.

All 47 kernel files remain byte-for-byte unchanged; shared firmware is untouched.
Hardware testing and publication are not included. Exact results and hashes are
in `default/native/iteration171-verification.json`, with the tested ROM/ELF/HEX
archived under `default/native/iteration171-build42`.
