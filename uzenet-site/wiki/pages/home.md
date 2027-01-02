# UzeNet Wiki

Welcome to the official **UzeNet Documentation Wiki** — technical manuals, developer guides, and protocol references for **Bootloader 6**, the **UzeNet ESP8266 Coprocessor**, **UzenetOS (UNOS)**, and **UzeNet Networking**.

Every page includes a **Copy MediaWiki** button in the top bar so documentation can also be shared directly on [uzebox.org/wiki](https://uzebox.org/wiki/Uzenet).

---

## Quick Navigation

### New here?
- **[UNTool Walkthrough](#untool)** — Set up a real Uzebox for UzeNet, with a picture of every screen: firmware, Wi-Fi, registering the console, updates, backups and repairs.

### Bootloader 6 (`BL6 v6.0`)
- **[Bootloader 6 Documentation](#bootloader6)** — Features vs. BL5, Joypad/SNES Mouse/PS2 Keyboard controls, `[SD]` / `[ONLINE]` / `[LIVE]` tabs, all 12 Settings & 11 themes, LAN Dev Push (`:6060`), `AT+UN*` commands, and installation via `UN_TOOL.UZE`.
- **[Custom Game Loading Screens](#bl6-custom-loading)** — Complete developer guide for the `'B','S'` SPI RAM mailbox (`uzenet_bar.h`): custom fonts, per-scanline gradients, `16×16` RGB332 logos, matched-vs-written glyphs, 4-frame animated tips, and skippable post-flash holds.

### UzeNet ESP8266 Coprocessor
- **[Overview, Transport & Arena](#coproc-overview)** — `AT+COPROC` entry/exit, baud rates up to `3.58 Mbaud`, `0xA5`/`0xA6` framing, `PA7` hardware mux, Arena slots, `EXEC_CHAIN`, and `un_coproc_avr.h`.
- **[2D/3D Graphics & 2.5D Portal Renderer](#coproc-graphics)** — Framebuffer modes (`1bpp`/`2bpp`/`4bpp`/`8bpp`/`HAM4`), 34 `FB_OP_*` primitives, Tilemaps, TMS9918A/STIC, `PORTAL_RENDER`, and `DIRTY_RLE`/`BTC4`/`CCC` readback.
- **[3D Math, Physics, AI & Compression](#coproc-compute)** — BSP/3D transform/sort, raycast, AABB collide, math & physics batches, A* pathfinding, flow fields, FOV, ProcGen, lightmaps, FNV-1a/TRNG, and LZ4/Inflate/RLE.
- **[32-Voice APU, Spatial SFX & Voice Chat](#coproc-audio)** — 12 waveform/ADPCM/SNES BRR4/SID/OPL2 sources, ADSR/filter/echo, Pin/DAC, UMX1 radio streams, UZMOD tracker, guest MMIO binding, and full-duplex Voice Chat.
- **[Bit Rate Reduction X (`BRRX` 1–4 Bit Audio)](#brrx-audio)** — `BRR1`–`BRR4` block-adaptive audio guide, SNR/bitrate benchmarks vs. `dconvert` ADPCMx / `FAST16` / IMA ADPCM, ATmega644 HSYNC vs. buffered VBlank decoders, Coprocessor streaming, Radio, and UzeMic codec trade-offs.
- **[16-Bit VM, Fibers & `vmcc` C Compiler](#coproc-vm)** — `VM_CONFIG`/`VM_STEP`, cooperative fibers, v1 ISA & syscalls (`__fb_draw`, `__apu_write`), `vmcc.py` Tiny-C compiler, and UNOS `.UAP` applets.
- **[Guest CPU Emulation Offload](#coproc-cpus)** — Cycle-budgeted 6502, Z80/SM83, 68000, CP1610, and 6809 cores, 4 KiB LRU pager, bank mapping, MMIO logs/VM-hooks, and virtual CRT beam clock.
- **[Flash Cache, OTA, Clock & UMX1 Tunnel](#coproc-system)** — Raw flash & wear-leveled `FLASH_SLOT` multi-game cache, dual-slot OTA, NTP/RTC UTC clock, and `UMX_IO` 16-stream multiplexed tunnel.

### Operating System & Networking
- **[UzenetOS (UNOS) Build 6](#unos)** — SymbOS-class 288×216 Console Hub with 30 embedded VM apps: Game Library, ROM Store, UzeNet Live, EEPROM Save Manager, Unified Settings, Paint, UzeCalc, IRC, Radio, and more.
- **[OS Runtime & `UMX_IO` Contract](#os-runtime)** — Minimal ATmega644 OS runtime contract (`borrow_net`, `AT+UNMUX`, `COPROC_CMD_UMX_IO`).
- **[UzeNet Protocol v4](#protocol)** — Core UzeNet framing, sessions, rooms, and wire protocol reference.

---

## Useful Links
- **Live Browser Emulator**: [uzenet.us/try/](https://uzenet.us/try/)
- **ROMs & Firmware Downloads**: [uzenet.us/roms.html](https://uzenet.us/roms.html)
- **Getting Started**: [uzenet.us/getstarted.html](https://uzenet.us/getstarted.html)
- **GitHub Source**: [github.com/weber21w/uzenet-main](https://github.com/weber21w/uzenet-main)
