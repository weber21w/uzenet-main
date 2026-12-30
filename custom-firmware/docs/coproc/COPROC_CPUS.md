# UzeNet Coprocessor — Guest CPU Emulation Offload

The Coprocessor embeds **five cycle-budgeted classic CPU cores** plus a generic **4 KiB LRU pager**, **declarative bank mapper**, **MMIO trap/log/VM-hook bus**, and a **virtual beam clock + stamped event tape** (`custom-firmware/src/uzenet_coproc_cpu.c`).

## Architectural Philosophy: Universal Primitives, Never Hardcoded Emulators

Rather than hardcoding complete console or arcade emulators into the ESP8266 firmware, every CPU and bus command was designed by comparing the requirements of **many different classic machines side-by-side** — Atari 2600, NES, Game Boy, Sega Master System / Game Gear, ColecoVision, MSX, Intellivision, Vectrex, C64, and classic 6502/Z80/6809/68000 arcade boards — to arrive at a **single central set of flexible building blocks**:

- **We only hardcode what systems universally share**: standard CPU instruction execution (`6502`, `Z80` with `SM83` mode flag, `68000`, `CP1610`, `6809`), demand-paged memory (`CPU_PAGER`), address-space remapping (`CPU_MEM_MAP`), declarative bank-switch rules (`CPU_BANK_MAP`), buffered MMIO traps/logs (`CPU_MMIO` / `CPU_MMIO_LOG`), and cycle-accurate beam/timer event stamping (`CPU_BEAM`).
- **We never hardcode a complete console or game**: guest ROM mappers, unusual hardware quirks, controller wiring, palette choices, video scaling, and custom peripheral chips stay **completely outside the firmware** — driven declaratively by the Uzebox `.UZE` ROM itself, or scripted in a tiny sandboxed **Coprocessor VM** handler attached via `CPU_IO_HOOK`.
- **Result**: A tiny, fixed ~22 KiB firmware footprint that can run systems we planned for *and* new machines, mappers, or hybrid Uzebox games we haven't even built yet — without ever requiring a custom ESP8266 firmware fork.

---

## 1. Supported Guest CPU Cores (`COPROC_CMD_CPU_CONFIG = 0x40`)

| Core Constant | ID | Architecture | Notes / Example Targets |
|---|---:|---|---|
| `COPROC_CPU_6502` | `1` | MOS 6502 / HuC6280 (8-bit) | Atari 2600, NES, C64, Apple II, Vectrex/arcade; PC Engine (`COPROC_CPU_CFG_HUC6280` flag) |
| `COPROC_CPU_Z80` (`COPROC_CPU_LR35902`) | `2` | Zilog Z80 / SM83 (8-bit) | Game Boy (`COPROC_CPU_CFG_SM83` flag), SMS, ColecoVision, MSX, UNOS Z80 shell |
| `COPROC_CPU_68000` | `3` | Motorola 68000 (16/32-bit) | Classic arcade / 16-bit compute offload |
| `COPROC_CPU_CP1610` | `4` | GI CP1610 (16-bit word-addressed) | Intellivision (pairs with `COPROC_FB_OP_STIC`) |
| `COPROC_CPU_6809` | `5` | Motorola 6809 (8/16-bit) | Vectrex, CoCo, Dragon, classic Williams/Konami arcade |

Flags in `CPU_CONFIG`: `COPROC_CPU_CFG_RESET` (bit `0`, reset registers/PC/SP), `COPROC_CPU_CFG_SM83` (bit `1`, enables Game Boy SM83 opcodes & flags on the Z80 core), `COPROC_CPU_CFG_HUC6280` (bit `2`, the PC Engine's instructions on the 6502 core; 2 MB build, feature level 1).

### HuC6280 mode

- Give `entry_pc` yourself: the reset vector is not read. The zero page and stack are at `$2000` and `$2100`.
- **Banks belong to the I/O hook program** (`CPU_IO_HOOK` in VM mode). `TAM` calls it with `op = 5`, `addr` = the page mask and `val` = A; `TMA` calls it with `op = 6` and takes `val` back. The program maps pages with `CPU_MEM_MAP`.
- `ST0`, `ST1`, `ST2` are writes to addresses `0`, `2` and `3`, so the hook range must include them for a VDC.
- Interrupts, through the hook's `ctl_flags`: bit `0` is IRQ1 (`$FFF8`), bit `4` the timer (`$FFFA`). Set the flags on every call; bit `4` is not handed back. `BRK` goes through `$FFF6`, NMI through `$FFFC`.
- **Waiting loops are skipped.** A loop shorter than 16 bytes that only reads and comes round with the same registers jumps ahead to `next_event_cyc`, or to the end of the budget. The hook program must therefore announce its next event. A loop that waits for one particular value of a running counter can miss it.

---

## 2. Command Reference (`0x40..0x4C`)

| Opcode | Command | Reply | Description |
|---:|---|---|---|
| `0x40` | `CPU_CONFIG` | `ACK` | Select `cpu_kind`, bind main `mem_slot`, initial `entry_pc`, `sp`, and `flags` |
| `0x41` | `CPU_STEP` | `CPU_RESULT (0xC0)` | Execute up to `cycle_budget` guest cycles; returns `status`, `pc`, `a`, cycles run, and `out_bytes` snapshot |
| `0x42` | `CPU_IRQ` | `ACK` | Assert/deassert `PULSE`, `NMI`, `LEVEL_ON`, or `LEVEL_OFF` interrupt |
| `0x43` | `CPU_PAGER` | `ACK` | Configure 4 KiB LRU demand pager backed by ESP Flash or Host (`STATUS_PAGE_MISS`) |
| `0x44` | `CPU_PAGE_LOAD` | `ACK` | Populate a requested 4 KiB guest page after `PAGE_MISS` |
| `0x45` | `CPU_MMIO` | `ACK` | Configure a fast 32-byte shared MMIO mailbox region (zero traps on reads/writes) |
| `0x46` | `CPU_BANK_MAP` | `ACK` | Install up to `4` declarative ROM/RAM bank-switch rules (`ZERO_IS_1`, `SWALLOW_WR`) — runs natively on ESP with zero AVR round-trips |
| `0x47` | `CPU_MMIO_LOG` | `MMIO_LOG (0xC1)` / `COMPACT (0xC2)` | Lazy 64-entry MMIO write/read trap ring (`PASS_THROUGH`/`DRAIN`/`TRAP_READS`/`Z80_IO`); auto-uses 2-byte `{off, val}` compact format when range `<= 255 B` |
| `0x48` | `CPU_MEM_MAP` | `ACK` | Map multiple guest address regions (ROM, RAM, mirror, flash-backed) |
| `0x49` | `CPU_MEM_IO` | `CPU_MEM (0xC4)` | Read or write arbitrary guest bus memory directly from AVR |
| `0x4A` | `CPU_CTL` | `CPU_REGS (0xC3)` / `ACK` | `GET_REGS`, `SET_REGS`, `SET_BREAKPOINTS`, `IO_REPLY`, or `SET_ADDR_MAP` (up to 8 remapping rules) |
| `0x4B` | `CPU_IO_HOOK` | `ACK` | Route guest I/O or MMIO reads/writes directly into a **Coprocessor VM** handler (`coproc_io_vm_mbox_t`) on ESP — emulates custom mappers/timers at zero UART cost! |
| `0x4C` | `CPU_BEAM` | `ACK` / `MMIO_LOG` | Virtual CRT beam clock, cycle-stamped register event tape, lazy timers, and scanline read-barrier (`STATUS_SYNC_VIDEO` / `STATUS_TAPE_FULL`) for raster-exact systems like Atari 2600 TIA/RIOT |

---

## 3. `CPU_STEP` Stop Reasons (`COPROC_CPU_STATUS_*`)

| Code | Status | Meaning |
|---:|---|---|
| `0x00` | `OK` | Completed requested cycle budget cleanly |
| `0x01` | `HALTED` | Guest CPU executed halt / sleep |
| `0x02` | `PAGE_MISS` | Pager missed on a 4 KiB page — fulfill via `CPU_PAGE_LOAD` and resume |
| `0x03` | `BREAKPOINT` | Hit a PC breakpoint set via `CPU_CTL` |
| `0x04..0x06` | `IO_READ` / `IO_WRITE` / `IO_TRAP` | Guest hit a trapped MMIO/port address — reply via `CPU_CTL_IO_REPLY` |
| `0x07` | `SYNC_VIDEO` | Virtual beam reached `stop_at_line` or a read-barrier register |
| `0x08` | `TAPE_FULL` | Virtual beam event tape filled — flush & resume |
| `0xFF` | `FAULT` | Invalid opcode or bus fault |

---

## 4. Putting the Primitives Together (Zero-Hardcoding Pattern)

1. **Load Guest ROM**: Cache large ROMs once in ESP Flash via `COPROC_CMD_FLASH_SLOT` (zero flash wear across boots) and back the 4 KiB LRU `CPU_PAGER` directly from flash.
2. **Automate Banking & Audio**: Install `CPU_BANK_MAP` rules for mappers (e.g., MBC1/3/5, UNROM, Sega Mapper) and `APU_MMIO_BIND` rules so guest sound-register writes drive the 32-voice Coprocessor APU directly on the ESP8266.
3. **Frame Loop on AVR**:
   - Write controller state into the 32 B `CPU_MMIO` mailbox.
   - Issue `CPU_STEP` for one frame's cycles (e.g., `~59,736` cycles for 6502 NTSC, `~70,224` for Game Boy SM83), optionally pulsing VBlank `CPU_IRQ`.
   - Render video via `FB_TILE_BLIT` / `FB_OP_BITMAP_SCALE` / `FB_OP_TMS9918` / `FB_OP_STIC` / `FB_OP_RASTER_LAYERS`, read back delta lines via `FB_READ_DIRTY_BATCH` (or `FB_READ_LINES`), and fetch frame audio via `APU_RENDER`.
   - **Zero-Round-Trip Hybrid Mode**: Configure both `CPU_CONFIG` and `VM_CONFIG` simultaneously and drive the entire frame loop (per-scanline `SYS_CPU_STEP`, `SYS_CPU_IRQ`, `SYS_MEMOP` / `SLOT_COPY`, `SYS_FB_DRAW`, `SYS_APU_WRITE`) in **one** `VM_STEP` call — optionally flagged with `COPROC_FLAG_DEFER_RSP` to overlap execution with AVR's `13.2 ms` active display (see [COPROC_EMULATOR_OPTIMIZATION.md](COPROC_EMULATOR_OPTIMIZATION.md)).
