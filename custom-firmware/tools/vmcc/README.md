# vmcc: C compiler for the coprocessor VM

`vmcc` compiles a subset of C to the coprocessor's bytecode VM (`VM_CONFIG`,
`VM_STEP` and the fiber commands in `src/uzenet_coproc.c`). Game logic, NPC
scripts, monster AI and renderer front ends can then run on the ESP8266
instead of the 644. It targets the standard v1 ISA (firmware `29caeb65` and
later: Z/N/V/C flags, `ADDI`, `MUL`/`DIV`/`MOD`, extended loads/stores,
`LDI32`, `BR16`/`CALL16`); see the opcode comment in
`include/uzenet_coproc.h`.

```sh
python3 tools/vmcc/vmcc.py game.c ai.c -o build/game --list
```

This writes:

| File | Contents |
|---|---|
| `game.code.bin` | `VM_CODE` slot image (16-bit little-endian words) |
| `game.data.bin` | `VM_DATA` slot image: globals at address 4 and up, then zeroed stack space |
| `game.h` | `#define`s for the AVR side: sizes, entry PCs, global addresses |
| `game.map` | symbol table |
| `game.lst` | disassembly (with `--list`) |

## Running it from the AVR

1. `ARENA_LOAD` `game.code.bin` into one slot (type `COPROC_BUF_VM_CODE`) and
   `game.data.bin` into another (`COPROC_BUF_VM_DATA`). Slots load in chunks
   of up to 1 KiB using `byte_offset`.
2. `VM_CONFIG` with `entry_pc = GAME_ENTRY_main` and
   `stack_top = GAME_STACK_TOP`.
3. Each frame, send `VM_STEP` with `reset_pc = 1` the first time and 0
   after that. `in_offset`/`in_bytes` write input into a global, for example
   `GAME_input`. `out_offset`/`out_bytes` read results back. `fuel_limit`
   caps the instructions run per step (at most 65,535).

A program written as a frame loop keeps its state between steps:

```c
#include "vmcc.h"
struct pad { int buttons; } input;     /* written by VM_STEP in_offset */
int result[8];                         /* read back with out_offset */

int main(void)
{
    for (;;) {
        /* ... update using input ... */
        __yield();                     /* VM_STEP returns here; the next one resumes */
    }
}
```

`--entry NAME` (repeatable) adds more entry points, for example to start a
function as a fiber with `VM_FIBER_CTL` spawn. Each entry gets a stub that
calls the function and then halts, so a fiber entry may return.

## Language

Supported:
- `char` (signed), `short`, `int`/`long` (32-bit), with `unsigned` forms;
  pointers (32-bit), arrays, `struct`, `union`, `enum`, `typedef`, and
  function pointers.
- All C operators, `if`/`while`/`do`/`for`/`switch`/`goto`, local and global
  initializers (including pointers and function pointers in global tables),
  and `static` locals.
- A preprocessor with `#include`, object and function-like macros (`#`,
  `##`, `__VA_ARGS__`), and `#if`/`#ifdef`/`#elif`/`#else`. vmcc defines
  `__VMCC__`.
- Several source files linked together; `static` functions and globals stay
  private to their file.
- Runtime functions, linked only when used: `memcpy`, `memset`, `memcmp`,
  `strlen`, `strcmp`. A program's own definition of one
  of these replaces the runtime one.

Not supported: floating point, `long long`, passing or returning structs by
value (pass pointers), varargs, bit-fields, compound literals, VLAs.

### Fixed point

`include/vmcc.h` maps the VM's Q16.16 instructions to intrinsics. Under a host
compiler it supplies equivalent C, so the same file builds natively for testing:

| Intrinsic | Meaning |
|---|---|
| `__mulq(a, b)` | `(a * b) >> 16` with a 64-bit product (one instruction) |
| `__divq(a, b)` | `(a << 16) / b` (one instruction; `b == 0` faults the VM) |
| `__yield()` | end this `VM_STEP`; the next one continues here |
| `__halt()` | stop the program |
| `__fb_draw(p, n)` | run `n` bytes of `COPROC_FB_OP_*` records at `p` (`SYS FB_DRAW`); returns 0 or a `COPROC_ERR_*` code |

`fixed`, `FIX(x)`, `FIX_INT(f)` and `FIX_ONE` are helper macros.

## How it maps to the VM

| Register | Use |
|---|---|
| r0 | always 0 |
| r1–r7 | expression temporaries; r1 also holds return values |
| r8–r11 | the 4 most-used locals whose address is never taken (callee-saved) |
| r12 | frame pointer |
| r13 | stack pointer |
| r14 | scratch for constant operands (shift counts, compare and mask values) |
| r15 | program counter |

- Arguments are 32-bit stack slots stored by the caller. The callee saves
  r12 and any of r8–r11 it uses.
- Every C operator is one VM instruction, plus a constant load when one
  side is a constant:
  - `*`, `/`, `%` use `MUL`, `SDIV`/`UDIV`, `SMOD`/`UMOD`. Unsigned division
    and remainder by a power of two become a shift or a mask.
  - `<`, `<=`, `>`, `>=` are `CMP` plus one branch: `LT`/`LE`/`GT`/`GE`
    for signed operands, `LO`/`LS`/`HI`/`HS` for unsigned ones and pointers.
  - `x += c` and `x++` use `ADDI` when `c` fits in 8 bits.
  - Constants take 1 word (8-bit), 2 (`LDI16`) or 3 (`LDI32`), always one
    instruction.
- Loads and stores use the 1-word form when the offset fits its 4-bit
  scaled field, and the 2-word extended form otherwise (signed 16-bit
  offset). Globals are addressed absolutely off r0, with no address load.
  `signed char` and `unsigned short` loads use `LD8S`/`LD16U`.
- Branches and calls reach ±127 instructions; farther ones become
  `BR16`/`CALL16` automatically.
- When an expression needs more than 7 temporaries, values are spilled to
  the stack.
- The data slot can be at most 32 KiB, so every global is reachable with a
  signed 16-bit offset. Code can be up to 32,767 words.
- Division by zero faults the VM (fault code 2) instead of trapping.
  `INT_MIN / -1` gives `INT_MIN` and `INT_MIN % -1` gives 0.

## Tests

```sh
python3 tools/vmcc/tests/run_tests.py            # also run by tools/check.py
python3 tools/vmcc/tests/run_tests.py --fuzz 200 # more random programs
python3 tools/vmcc/tests/run_tests.py --fuzz 100 --fuzz-seed 1000  # deeper expressions
```

Each `tests/t_*.c` and each generated random-expression program is built
twice: natively with the host compiler (`-fwrapv`), and with vmcc, then run
on the firmware's own VM through `vmrun.c`, which drives
`src/uzenet_coproc.c` through `ARENA_LOAD`/`VM_CONFIG`/`VM_STEP`. The two
result lists must match exactly.

`vmrun` is also useful on its own:

```sh
cc -std=c99 -O2 -Iinclude src/uzenet_coproc.c src/uzenet_coproc_cpu.c tools/vmcc/vmrun.c -o build/vmrun
build/vmrun game.code.bin game.data.bin --entry 0 --in 1032:01000000 --frames 3 --out 4:16
```

## Drawing from the VM

`__fb_draw()` hands a display list in the data slot to the framebuffer, so a
VM program can batch its own drawing without a round trip to the 644. Each op
costs one unit of fuel. In a host build, `vmcc.h` turns it into a call to
`__vmcc_host_fb_draw()`, which the host program supplies (for example by
sending `COPROC_CMD_FB_DRAW` to a `coproc_ctx_t`). `vmrun --fb WxH --fb-out
FILE` configures an 8bpp framebuffer and saves it afterwards.
`client-programs/Marquee/` uses this for a whole 2.5D renderer.

`opt.py` then goes over each function: it computes results where they are wanted,
reuses constants and loaded values, and drops needless compares, jumps and dead
code. Programs get 7-9 % smaller and take 6-16 % fewer steps. `VMCC_O0=1` in the
environment leaves it out. `tests/run_tests.py` checks both.

Performance note: only 4 locals per function live in registers (r8–r11);
the rest are loaded and stored around every use. Hot loops with many live
values pay for this; a register allocator would be the next big gain.
