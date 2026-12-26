# UzePrion Real-Hardware Notes & Emulator Accuracy Gaps

Observed on physical Uzebox + ESP8266 UzeNet hardware (2026-12-23) while bringing up `UZEPRION.UZE` (`AT+COPROC` / PA7 + `vmcc` Bytecode VM + 192×84 RGB332 CCC display).

---

## 1. Hardware Findings That Passed in Emulation (`cuzebox-ex`)

| # | Real Hardware Result | Why `cuzebox-ex` / Web Emu Hid It | Accuracy Fix for Emulators |
| :--- | :--- | :--- | :--- |
| **1** | **`ERR5: FB_CONFIG OOM (192x84)`** after PA7 → `AT+COPROC` (`24–26 KiB` arena) succeeded. Physical ESP8266 free DRAM with Wi-Fi + LwIP is ~36–40 KiB total; `arena (24–26 KiB) + fb_pixels (192×84 = 16,128 B) + ctx/rx (~3 KiB)` ≈ **43–45 KiB** exhausted ESP8266 heap during `cp_alloc(ctx, 16128)` inside `COPROC_CMD_FB_CONFIG`. | `cu_esp_coproc.inc` and WASM `browser_uart.inc` default to a `65,536 B` arena and back `cp_alloc()` (`fb_pixels`, `fb_prev`, `scratch`) with unbounded host `malloc()`. | Add an opt-in (or default-on) **ESP8266 DRAM Heap Budget** in `cu_esp_coproc.inc` & `browser_uart.inc` (e.g., `~38–40 KiB` total across `coproc_ctx_t + coproc_rx_t + arena + fb_pixels + fb_prev + scratch`, plus a realistic largest-contiguous-block cap like `24–28 KiB`). Return `COPROC_ERR_ARENA_OOM` / `AT+COPROC ERROR` when exceeded! |
| **2** | **PA7 Online Mode Arena (`12 KiB`) vs Standalone `AT+COPROC` (`16–28 KiB`)** — real firmware (`un_coproc.inc`) defaults to `UN_COPROC_ONLINE_ARENA_BYTES = 12,288 B` when entering via PA7 `0xA5` mux, whereas `cu_esp_coproc.inc` uses `16,384 B`. | `CU_COPROC_ONLINE_ARENA_BYTES` in `cu_esp_coproc.inc` is `16384` (4 KiB larger than real ESP8266's `12288`). | Match `CU_COPROC_ONLINE_ARENA_BYTES` to `12288u` (matching `un_coproc.inc:19`) so ROMs that assume ≥16 KiB in PA7 mode fail immediately in emulation. |
| **3** | **Active-Video UART Overrun & ISR Byte Stealing during Boot** — AT replies at 9600/115200 dropped while active video scanout was enabled, and 3.58 Mbaud `PONG` dropped 1 byte (`26 KiB << 8 = 6656 KiB`) when `g_uart_isr_catch_en == 0` during HSYNC sync pulses. | `cuzebox-ex` caught the 3.58M HSYNC overrun accurately (good!), but tolerated immediate `115200` `AT+COPROC` without PA7 entry or open-drain `PD3` reset. | Default `cuzebox-ex` ESP8266 UART boot speed to **`9600` bps** (matching factory Uzebox hardware) and enforce strict open-drain PA7/PD3 pin modeling (warn if AVR drives PD3/PA7 push-pull HIGH at 5V!). |
| **4** | **Step-up Baud Sensitivity (`9600 → 447K → 895K → 1.79M → 3.58M`)** — real ESP8266 PCBs need `~45 ms` settle after `COPROC_CMD_SET_BAUD` + `tx_flush()` and may cap below `3.58 Mbaud` due to +1.59% clock skew / trace capacitance. | `cuzebox-ex` switches baud instantaneously and accepts `3.58 Mbaud` with zero framing errors. | Add an optional `--esp-max-baud` / framing-error threshold flag in `cuzebox-ex` (e.g., simulate realistic 447K/895K/1.79M PCB caps) so ROM baud-fallback ladders and blanking windows get exercised in CI. |
| **5** | **WASM Web Emulator (`browser_uart.inc`) Zero-Cycle Latency** — `web_cp_send()` replies synchronously with 0 simulated ESP cycles, whereas native `cu_esp_coproc.inc` simulates `ucp_estimate_esp_cycles()` (~38 ESP cyc/VM step). | A ROM that pipelines `VM_STEP` during active video (expecting the reply ~117 scanlines later in VBLANK) works on native `cuzebox-ex` & real hardware, but gets an immediate reply during active video (`DOR0`) on `/try/`. | Port `ucp_estimate_esp_cycles()` + deferred TX queue (`ucp_ready_at_cycle`) from `cu_esp_coproc.inc` into `uzenet-browser/browser_uart.inc` so Web and Native `cuzebox-ex` share identical coprocessor timing. |

---

## 2. Resolved — Fits Inside Physical ESP8266's `29,696 B` Heap Limit!

Verified in `cuzebox-ex` with its updated real-ESP8266 heap cap (`CU_COPROC_ESP8266_HEAP_LIMIT = 29,696 B`, `CU_COPROC_CTX_RX_ESP_BYTES = 2,816 B`, `CU_COPROC_ONLINE_ARENA_BYTES = 12,288 B`):

1. **Why `PACKED_4BPP` Couldn't Be Used Directly:**
   - `uzenet_coproc.c` (`COPROC_FB_PACK_CCC`) returns `COPROC_ERR_UNSUPPORTED` on `PACKED_2BPP` / `PACKED_4BPP` framebuffers.
   - `COPROC_CMD_FB_READ_LINES` also permanently allocates `tx_scratch = COPROC_MAX_PAYLOAD (2,048 B)`.
   - Total ESP8266 DRAM available for `arena + fb_pixels` is therefore **`29,696 - 2,816 - 2,048 = 24,832 B`**.
2. **Shrunk VM Arena (`24,842 B` → `19,692 B`, `-5,150 B`):**
   - Unified `g_height` + `g_tcol` + `g_world` (`2,560 B`) into a single `g_map[1024]` (`{virus:1, env:3, h4:4}`), deduplicated color-variant models via `col_ov`, trimmed bytecode with pointer helpers (`near3d`, `proj_world`, `draw_mdl`, `spawn_shot`/`spawn_part`, `draw_quad`), and verified stack watermark (`<= 404 B` inside `--stack 512`).
   - `AT+COPROC=1,0,19712` requests the exact aligned arena size (`PRION_VM_ARENA_REQ = 19,712 B`).
3. **Adaptive Multi-Band 8bpp RGB332 Framebuffer (`16.1K → 8.4K → 5.4K → 4.6K → 3.8K → 3.0K → 2.3K`):**
   - `coproc_link_load_vm()` pre-allocates the `2,048 B` `tx_scratch` using a `4×4` probe + shrinks FB to `1×1` BEFORE probing `kBandH[] = { 84, 44, 28, 24, 20, 16, 12 }` so `tx_scratch` never OOMs mid-game.
   - **Web Emulator / ESP32:** automatically picks **1-band `192×84` (`16,128 B`) + CCC delta**.
   - **Physical ESP8266 (`29,696 B` cap):** automatically picks **4-band `192×24` (`4,608 B` = 4.5 KiB FB, 0 B `fb_prev`)**:
     - `2,816 (ctx/rx) + 19,712 (arena) + 2,048 (tx_scratch) + 4,608 (192×24 FB) = 29,184 B <= 29,696 B` (**512 B** spare headroom!).
    - Both 1P Solo (`8 FPS` in 4-band, zero seams, zero HUD glitches) and live 2P UzeNet `UMX1` Co-op (`P1 + P2` side-by-side hovercrafts) verified in `cuzebox-ex` under the `29,696 B` cap!

---

## 3. Build 2 Upgrade — Crisp `160×160` 16-Color Per-Pixel 4bpp Mode

Build 2 replaces the blocky 4×4 CCC (`192×112`) mode with a **cycle-exact `160×160` 16-color 4bpp per-pixel SPI-RAM kernel (`src/video_4bpp.S`)** + **`COPROC_FMT_4BPP | COPROC_FB_FLAG_PACKED_4BPP`** + lossless **`COPROC_FB_PACK_RLE`** streaming:
- **Zero blockiness or color bleed:** Every pixel independently indexes the 16-color PICO-8 PRION palette via dual 256 B LUTs (`g_pal_hi`, `g_pal_lo`) at `9.000 clks/px` (`1,440` active clocks/line, `LOCK_TCNT1_260` leaving `23` spare main-loop clocks/line during active video).
- **Undistorted 4:3 projection:** `160×128` 3D viewport (`fx=84, fy=150`) eliminates Build 1's vertical squashing (`192×84`).
- **Even smaller ESP8266 DRAM footprint (`3.4 KiB` FB vs `4.5 KiB`):**
  - `2,816 (ctx/rx) + 19,712 (arena) + 2,048 (tx_scratch) + 240 (RLE line_buf) + 3,520 (160×44 3-band packed 4bpp FB) = 28,336 B <= 29,696 B` (**`1,360 B` spare headroom** on physical ESP8266!).
  - On **Web Emulator / ESP32**, automatically selects **1-band `160×128` (`10,240 B`)**.
  - Verified in `cuzebox-ex` under the `29,696 B` heap cap for both 1P Solo and live 2P UzeNet `UMX1` Co-op.

---

## 4. Build 3 Upgrade — 3.1× Frame-Rate Boost (`6 FPS → 19 FPS` on ESP8266, `~30 FPS` Web)

Build 3 keeps Build 2's razor-sharp 16-color per-pixel 4bpp look while boosting frame rate over **3×**:
- **Zero-SPI-cost 2× line-doubled 3D viewport (`src/video_4bpp.S`):** Renders the 3D scene at `160×64` (`5,120 B` packed 4bpp — **1-band on EVERY device**, even physical ESP8266's `29,696 B` heap!) and replays each even 3D scanline from an 80-byte SRAM line cache (`g_line_cache[80]`) on odd scanlines (`0` extra SPI RAM clocks, exact square `1:1` NTSC pixels across `160×128` scanlines!), while keeping the title screen and top/bottom HUD at full 1× vertical resolution (`160×160` title, `160×10` top HUD, `160×22` bottom HUD).
- **Nibble-packed 3D models & VM speedup (`tools/gen_prion_models.py`, `vm/prion_vm.c`):** Packed all 142 triangle faces into 2 B/face (`-284 B`), shrank the radar to square-aspect `16×8` (`-128 B`), centered the terrain mesh at `6×6` (`MESH_F=6`), inlined hot terrain/display-list paths, and fit `PRION_VM_ARENA_REQ = 19,456 B` + `5,120 B` 1-band FB inside `29,696 B`!
- **Pipelined direct-to-SPI-RAM RLE + self-tuning `vm_kick_line` (`src/coproc_link.c`):** Eliminated the 80 B stack copy, pipelined SPI writes across consecutive blanking lines, self-tuned `vm_kick_line` onto `sl = 210` VBLANK, and skipped redundant static bottom-HUD redraws — jumping from **6 FPS → 19 FPS** in `cuzebox-ex` under the `29,696 B` ESP8266 heap cap (`err_count = 0`).
