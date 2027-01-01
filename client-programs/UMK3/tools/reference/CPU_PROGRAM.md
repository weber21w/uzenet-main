# Embedded native AI decisions

`cpu_program.c` evaluates the same native attack and movement-arrival decisions
as the direct portable references `cpu_attack.c` and `cpu_arrival.c`. The
generator extracts the original weighted menus and difficulty probabilities,
then encodes control-flow nodes. It does not replace unsupported source
processes with approximations or simulated controller buttons.

Each node has four bytes: opcode, argument, true target/count, false target.
A target with bit7 set returns a source process entry. Choice nodes read the
weighted menu after exactly one native `randu` call. Air/Kano queries roll only
when their predicates are true; the very-far towards query precedes the air
query. Corner, distance, difficulty and drone-zone ordering match the source.
Arrival entries preserve direct close selection, strict counter distinctions,
the current-actor short-height result and the native run-menu weights.

The current graph has30 nodes and91 table bytes,211 bytes total. It is trusted
generated data with byte-addressed tables; generation checks targets, table
extents and acyclic paths. The interpreter has a64-node execution bound and
rejects invalid difficulty values without consuming RNG. This is a decision
format, not a general animation, defensive or process scheduler.

Host C reads ordinary memory. The optimized AVR C binds the same reads to the
existing `Read` SPI function. The decision bytes live at the end of `MK.DAT`,
after the arena exporter has appended its resident layer rows, and before the
audio exporter chooses its aligned base. Placing them earlier changes the
later arena addresses and breaks reuse of the existing prefix. The normal
single-file `dependency=UMK3.ALL` packaging carries this data; it adds no
separate runtime SD file. No new resident table SRAM is required.

Evidence includes7,040 attack cases,6,400 arrival cases and a4,096-step mixed
state sequence against execution of extracted original C, including every RNG
byte. Both standalone AVR instructions and the actual LTO-specialized game
function are checked against those original bodies in13,440 cases. The
instruction model traps bounded SPI reads; its cycle counts exclude service
inside `Read`. Whole-game emulator cases separately check that service,
ordering, active stack depth and audio continuity. The current frontend is
fixed Normal; other profile values in function-model tests are explicit
synthetic input snapshots, not selectable game settings.

```sh
UMK3_CPU_RNG_SANITIZE=1 python3 -m unittest discover -s tools -p test_cpu_program.py -v
python3 tools/check_cpu_program_avr.py
python3 tools/check_cpu_program_avr.py --game-artifacts build/forming-lab/demos/native-ai-program/build/candidate
```

The current isolated prototype occupies62,670 program bytes and3,772 static
SRAM bytes,214 fewer flash bytes than the direct-C arrival prototype. An
independent full asset export reproduces its linked binary and complete
payload. It still exceeds the61,440-byte application limit by1,230 bytes and
does not implement the remaining native leaf/exit/defensive processes. It is
not a distributable UZE or a claim of full UMK3/physical-hardware parity. The
public/default Build5 remains unchanged.
