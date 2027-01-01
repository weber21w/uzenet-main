# Native CPU random-number foundation

`cpu_random.c` implements the six-byte MKUTIL.C `randomize`, `nrand`, `random`,
`randu`, and `randper` source contract. `cpu_random_avr.S` replaces only `nrand`
with ATmega644 assembly; the other routines retain the same portable reference.
`UMK3_NRAND_EXTERNAL` selects the assembly definition at compile time.

The reference explicitly models signed 16-bit state, signed 32-bit products,
truncation toward zero in seed division, wrapping state updates, and the
unsigned 32-bit `LONG` probability/range calculations. Probability zero still
consumes two words; range zero consumes none. Initial PS1 seeds come from the
hardware counter. Native counter values and game-wide RNG call order have not
been reproduced or substituted with invented constants.

Run from the project directory:

```sh
UMK3_CPU_RNG_SANITIZE=1 python3 -m unittest discover -s tools -p test_source_cpu_random.py -v
python3 tools/check_cpu_random_avr.py
python3 tools/check_cpu_random_avr.py --optimized --out build/native-random-opt
```

The host tests cover every 16-bit word in each state position against signed
comparison/wrap boundaries, 32 long sequences, seed arithmetic, unsigned
products, range limits and probability thresholds. Each standalone linked AVR
build executes 4,439 cases against the independent Python source oracle and
checks all six state bytes, return values, zero register, preserved registers
and stack restoration.

The initial GCC15.1.0 standalone builds occupy 664 bytes for portable C and
608 bytes with assembly, including all five entry points and linked arithmetic
helpers. Assembly `nrand` takes 62–63 model cycles versus 109–115 for compiled C.
These are isolated totals, not measured incremental game-ROM costs.

This foundation is **not linked into Development Build 5**. Its CPU still uses
an adapted planner. Full native decision menus, committed movement, defensive
processes, initialization and shared RNG call ordering remain integration work.
The tests establish source-derived arithmetic and AVR ABI behavior; they do not
prove retail instruction matching or whole-game AI fidelity.
