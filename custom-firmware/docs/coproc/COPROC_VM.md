# UzeNet Coprocessor — 16-Bit Bytecode VM, Fibers & `vmcc` C Compiler

The Coprocessor includes a fast, sandboxed **32-bit register / 16-bit instruction bytecode VM (v1 ISA)** with native Q16.16 fixed-point math, direct framebuffer and APU syscalls, cooperative multi-tasking fibers, and a zero-dependency Python C compiler (**`vmcc`**). It lets games offload AI (e.g., MegaBomber / GrubWars), scripting, and entire desktop GUI apps (all 30 embedded **UNOS** `.UAP` apps!) onto the 80 MHz ESP8266 without consuming ATmega644 flash.

---

## 1. VM Commands (`0x30..0x33`)

| Opcode | Command | Reply | Description |
|---:|---|---|---|
| `0x30` | `VM_CONFIG` | `ACK` | Bind `code_slot` (`COPROC_BUF_VM_CODE`), `data_slot` (`COPROC_BUF_VM_DATA`), `entry_pc`, and `stack_top`. Two more bytes (`coproc_vm_config_tail_t`) set the step budget of the audio tick, 8192 if absent or 0; older firmware ignores them |
| `0x31` | `VM_STEP` | `VM_RESULT (0xB0)` | Copy `in_bytes` into `data_slot[in_offset]`, execute up to `fuel_limit` (`0..65535`) instructions (optionally resetting PC), and return `status`, `pc`, `steps`, + `out_bytes` from `data_slot[out_offset]` |
| `0x32` | `VM_FIBER_CTL` | `ACK` | Spawn, pause, resume, or kill independent cooperative fibers sharing the same code/data arena |
| `0x33` | `VM_FIBER_STEP` | `VM_RESULT (0xB0)` | Round-robin step active fibers with a fuel budget |

### `VM_RESULT` Status Codes
- `0x00 HALTED`: Program executed `SYS HALT` (or returned from entry stub)
- `0x01 YIELDED`: Program executed `SYS YIELD` (`__yield()`) — resumes right after `__yield()` on next `VM_STEP`
- `0x02 NO_FUEL`: Exhausted `fuel_limit` instructions — call `VM_STEP` again with `reset_pc=0, in_bytes=0` to continue
- `0xFF FAULT`: Division by zero, invalid opcode, or out-of-bounds memory access

---

## 2. Bytecode Architecture & Syscalls (v1 ISA)

- **Registers**: General-purpose 32-bit registers + Z/N/V/C condition flags + stack pointer (`SP`) in `data_slot`.
- **16-bit Little-Endian Instructions**: `SYS`, `LDI8`, `LDI16`, `ADD`, `SUB`, `MULQ16`, `DIVQ16`, `BIT` (`AND`/`OR`/`XOR`/`NOT`/`SHL`/`SHR`/`ASR`/`MOV`/`CMP`/`MUL`/`SDIV`/`UDIV`/`SMOD`/`UMOD`/`SXTB`/`ZXTH`), `LD8/16/32`, `ST8/16/32`, `BR` (15 signed/unsigned conditions), `CALL`/`RET`/extended 16-bit branches & `LDI32`, plus **`JMP_REG` (`0xFE`)** and **`LD_CODE16` (`0xFF`)** for zero-RAM code-slot `switch` jump tables.
- **VM + Native CPU Coexistence**: `ctx->vm` is decoupled from the CPU union so `VM_CONFIG` and `CPU_CONFIG` (`6502`, `Z80`/`SM83`, `CP1610`, `6809`) can run concurrently, driven from VM via `SYS_CPU_STEP`/`SYS_CPU_IRQ`.
- **Built-In Syscalls (`COPROC_VM_SYS_*`)**:

| ID | Syscall | `vmcc.h` Intrinsic | Description |
|---:|---|---|---|
| `0x00` | `SYS_HALT` | `__halt()` | Stop execution (`STATUS_HALTED`) |
| `0x01` | `SYS_YIELD` | `__yield()` | Pause and return outputs to AVR (`STATUS_YIELDED`) |
| `0x02` | `SYS_FB_DRAW` | `__fb_draw(ptr, len)` | Execute `COPROC_FB_OP_*` display-list records (incl. `BITMAP_SCALE` & `TILE_BLIT`) straight into the ESP framebuffer at zero UART cost! |
| `0x03` | `SYS_APU_WRITE` | `__apu_write(ptr, len)` | Push `COPROC_APU_W_*` audio commands (incl. `PIN_BATCH`) directly into the 32-voice APU |
| `0x04` | `SYS_RAND` | — | Returns 32-bit hardware TRNG value in `r1` |
| `0x05` | `SYS_MATH` | — | Fast `sin` (`0`), `cos` (`1`), `isqrt` (`2`), `hypot` (`3`), `atan2` (`4`) |
| `0x06` | `SYS_MEMOP` | `__memop(op,d,s,n)` / `__slot_copy(...)` | Native C `memcpy` (`0`), `memset` (`1`), `memcmp` (`2`), and cross-slot `slot_copy` (`3`) — automatically powers `runtime.c`! |
| `0x07` | `SYS_CPU_STEP` | `__cpu_step(cyc, fl)` | Step active native guest CPU (`6502`, `Z80`/`SM83`, `CP1610`, `6809`) directly from VM |
| `0x08` | `SYS_CPU_IRQ` | `__cpu_irq(type, vec)` | Assert IRQ/NMI/level/FIRQ on active native guest CPU directly from VM |

> [!TIP]
> Dense C `switch` statements (`>= 4` cases, span `<= 256`, `>= 50%` dense) are automatically compiled by `vmcc` into `O(1)` code-slot jump tables using `LD_CODE16` + `JMP_REG` (`0 B` data RAM). See [COPROC_EMULATOR_OPTIMIZATION.md](COPROC_EMULATOR_OPTIMIZATION.md) for timing math and benchmarks.

---

## 3. Compiling C to VM Bytecode with `vmcc`

`custom-firmware/tools/vmcc/vmcc.py` compiles multi-file C directly into ready-to-load arena binaries:

```bash
python3 custom-firmware/tools/vmcc/vmcc.py game_ai.c path.c -o build/game_ai --list
```

Outputs:
- `game_ai.code.bin` → load via `ARENA_LOAD` (`COPROC_BUF_VM_CODE`)
- `game_ai.data.bin` → load via `ARENA_LOAD` (`COPROC_BUF_VM_DATA`, globals at offset 4+, zeroed stack above)
- `game_ai.h` → C `#define`s for AVR (`GAME_AI_ENTRY_main`, `GAME_AI_STACK_TOP`, global byte offsets)
- `game_ai.map` / `game_ai.lst` → symbol table & disassembly

### Supported C Subset
- **Supported**: signed/unsigned `char`/`short`/`int`/`long` (32-bit), 32-bit pointers, arrays, `struct`, `union`, `enum`, `typedef`, function pointers, `if`/`while`/`do`/`for`/`switch`/`goto`, `static` locals/globals, full preprocessor (`#include`, `#if`, `#define` with `#`/`##`/`__VA_ARGS__`, `__VMCC__`), multi-file linking, and automatic small runtime (`memcpy`, `memset`, `memcmp`, `strlen`, `strcmp`).
- **Not supported**: floating-point (use Q16.16 `__mulq`/`__divq`!), `long long`, pass/return struct by value (pass pointers), varargs, bit-fields, VLAs.

### Example: Stateful Frame-Loop VM Program

```c
#include "vmcc.h"

struct Input { short pad; short player_x; short player_y; } input;
int bot_dx, bot_dy;

int main(void) {
    int bx = 64 << 16, by = 64 << 16;
    for (;;) {
        int tx = (int)input.player_x << 16;
        int ty = (int)input.player_y << 16;
        int dx = tx - bx, dy = ty - by;
        bx += __mulq(dx, 0x00001000); /* Smooth Q16.16 pursuit */
        by += __mulq(dy, 0x00001000);
        bot_dx = bx >> 16;
        bot_dy = by >> 16;
        __yield(); /* Returns bot_dx/bot_dy to AVR; resumes here next frame */
    }
}
```

### Driving It from AVR
1. Load `code.bin` into slot `S_CODE` (`COPROC_BUF_VM_CODE`) and `data.bin` into slot `S_DATA` (`COPROC_BUF_VM_DATA`) via `ARENA_LOAD`.
2. Send `VM_CONFIG { S_CODE, S_DATA, ENTRY_main, STACK_TOP, 0 }`.
3. Each frame, send `VM_STEP` with `in_offset = OFFSET_input`, `in_bytes = sizeof(input)`, `out_offset = OFFSET_bot_dx`, `out_bytes = 8`, `reset_pc = (frame == 0)`.

> [!TIP]
> **UNOS `.UAP` Apps**: UNOS packages `vmcc` binaries into `.UAP` applets (using `client-programs/UNOS/tools/pack_uapp.py`) where `SYS_FB_DRAW` renders directly onto the ESP8266 288×216 framebuffer and `__yield()` cooperates with UNOS's host mailbox for SD/UNOSFS files, EEPROM saves, UMX1 networking, and Bootloader 6 launches.
