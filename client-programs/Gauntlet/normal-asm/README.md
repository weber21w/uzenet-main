# Normal 128K assembly runtime

The canonical 128K build compiles no project C sources. These ten `.S` files
replace the remaining C translation units, including their data declarations.
The original `.c` files remain regression references and support alternate
configurations, TAS and the separate high-color experiment.

Before this migration, 79 linked C routines plus two startup sections occupied
10,106 executable bytes. The initial assembly preserves the compiler's existing
instructions and data. It is a conversion baseline, not a claim that every
routine has been hand-optimized. The initial migration kept flash, SRAM and execution timing the
same. Subsequent hand tuning is recorded in HANDOFF.md. The assembly sources are now maintained directly; the build does not
regenerate them from C.

| Unit | Previous linked executable bytes |
| --- | ---: |
| Gauntlet | 3,790 |
| monsters | 3,762 |
| link | 1,176 |
| bootfs | 818 |
| uart | 220 |
| speech | 146 |
| uzeboxCore, including startup | 124 |
| game_audio | 70 |
| 2a03 and preview, data only | 0 |

The default `ASM_RUNTIME=1` selection applies to the canonical configuration:
ATmega644, normal wrapped renderer, BL5, Uzenet, local preview, no link cable,
diagnostics, passwords or test preset. Custom C flags and alternate feature
settings select the existing C path. For an explicit reference build, pass
`ASM_RUNTIME=0`. Forcing assembly with unsupported settings fails clearly.
The `.asm-runtime-config` stamp forces the relevant objects to rebuild when
switching modes, despite retaining their original object names and linker order.

For Linux, use the existing firmware checkout path, for example:

```sh
make -C default UZENET_FW=/home/datastream/dev/uzenet-master/custom-firmware \
  PYTHON=python3 GAUNT128.UZE Gauntlet.sym Gauntlet.hex size
python3 tools/audit_c_runtime.py \
  --uzenet-fw /home/datastream/dev/uzenet-master/custom-firmware \
  --out build/128k-all-asm/inventory-after.json
```

`contract.json` pins the data/layout headers used by the initial migration,
including external Uzenet types. A changed header stops the assembly build;
review and update the corresponding assembly and contract together. Do not
accept a changed hash without checking its instructions, offsets or tables.
Asset exporters continue to run normally. Header changes that affect embedded
tables or addresses require the corresponding assembly maintenance. The C
reference build remains available while making those changes.

The migrated files use `-g0`. Adding assembler-generated debug labels inhibits
some linker CALL/RET relaxation and adds 22 bytes without improving behavior.
Function and data symbols remain available in `Gauntlet.sym` and the ELF.

Uzenet's compatibility fingerprint includes these assembly sources. Changes
also rebuild `requests.o`, which embeds that fingerprint; this dependency is
explicit even when dependency-file inclusion is disabled.

At the initial migration, the assembly cartridge and a freshly rebuilt
`ASM_RUNTIME=0` reference were byte-identical, including initialized data and
bundled assets/saves. Only the Uzenet fingerprint and UZE CRC differed from the
earlier cartridge. That historical proof is in `build/128k-all-asm/`. Current
assembly can differ in instructions as hand tuning continues; C remains a
behavior reference.

The first tuning pass makes admitted `RenderCheckpoint` calls avoid the
register-save frame, saving 16 cycles and four ROM bytes while preserving the
wait path. A shared scheduler-link change recovers another four bytes and
saves four cycles per cached link. Current headroom is 84 bytes. Evidence is
in `build/128k-checkpoint-links/`; both crowded 720-update fixtures still have
zero partial publications or black frames.

The normal UART flow wrapper keeps SREG in r0 across the leaf um_flow. Its
AVR implementation is pinned in contract.json as well as its public header;
review that preservation assumption before updating the client assembly.
check_uart_entry_avr.py checks every flag byte, protocol phase and RX capacity
against the wrapper and exercises the module's real GPIO entry detector.
