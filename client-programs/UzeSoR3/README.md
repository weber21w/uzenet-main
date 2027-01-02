# UzeSoR3 — Streets of Rage 3 (Stage 1) for Uzebox

A hardware-authentic **Streets of Rage 3** Stage 1 beat-'em-up port for the **Uzebox** (ATmega644 @ 28.636363 MHz) utilizing the **128 KiB SPI RAM (`23LC1024`)** and **UzeNet ESP8266 Coprocessor**, packaged as a single standalone Packrom `.UZE` file (`UZESOR3.UZE`).

---

## Hardware Requirements

- **Uzebox** (ATmega644 @ 28.636363 MHz)
- **128 KiB SPI RAM** (`23LC1024` on `PA4`, `spiRamBanks=2`)
- **UzeNet ESP8266 Coprocessor** (`EspEmulationModel="1"`, 50 KiB offline DRAM cap, 4 MiB SPI Flash)
- **SD Card** (for first-boot streaming of the embedded Packrom dependency into ESP8266 Flash; supports both Bootloader5 FAT32/SDHC and no-bootloader compat mode)
- **1 or 2 SNES Controllers** (`PA0` = Player 1, `PA1` = Player 2)

---

## Single-File Packrom Distribution & First-Boot Caching

`UZESOR3.UZE` (`140,288 B`) bundles both the ATmega644 firmware (`30,618 B` Flash / `46.7%`) and the `78,336 B` (`153` SD sectors) `SOR3DATA.BIN` asset pack at exact Packrom dependency offset `61,952` (SD sector `121`, CRC32 `0xCD039875`):

1. **First boot (`ST_MISS`):** Queries ESP8266 `FLASH_SLOT` `"UZSOR301"`. On a cold cache miss, streams `153` sectors directly from `UZESOR3.UZE` on SD card via `bootlib.s` into ESP8266 4 MiB Flash (`FLASH_WRITE`) and verifies integrity via CRC32 `COMMIT`.
2. **Subsequent boots (`ST_HIT`):** CRC32 matches immediately in ESP8266 Flash — boots in ~5 NTSC fields (~83 ms) with **0 SD reads**.

---

## Features & Stage 1 Scope

- **All 4 Playable Heroes:** **Axel**, **Blaze**, **Skate**, and **Dr. Zan** — each with distinct power, speed, and extracted ROM sprites & HUD portraits.
- **1P & 2P Local Co-op:** Select `2P COOP` on the Title Screen or drop in mid-stage anytime with `P2 START`.
- **Authentic Streets of Rage 3 Mechanics:**
  - **3-hit combo** (`B` × 3) with combo finisher knockback
  - **Dash & Star-upgrading Blitz attack** (double-tap `Left`/`Right` + `B`, or dedicated `R` shortcut)
  - **Vertical Dodge Roll** (double-tap `Up`/`Down`, or dedicated `L` shortcut)
  - **Jump & Flying Jump Kick** (`A`, then `B` in mid-air)
  - **Back Attack** (`X`)
  - **Grapple System** (walk into stunned/close enemy → Knee Strikes `B`, Overhead/Back Throw `Dir + B`, or Vault over enemy `A`)
  - **Recharging SoR3 `OK` Special Gauge** (`Y` Defensive Special / `Dir + Y` Offensive Special — free when full, costs small HP when recharging)
  - **Destructible Props & Pickups:** Oil drums and wooden crates dropping Apples, Roast Chickens, Money bags, Knives, and Lead Pipes (swing or throw)
  - **Y-Depth Sorting**, hitstop, hit sparks, screen shake, and `"GO!>>"` wave progression
- **Full Stage 1 Progression:**
  1. **Burning Warehouse** (Waves 1–2: Galsia, Donovan, Signal)
  2. **Harbor Docks Night Street** (Wave 3: skyline palette transition & ambush)
  3. **Inferno Boss Room vs. Boss Shiva** (Wave 4: live in-place ESP8266 Flash enemy-sheet hot-swap `SLOT_ENEMY_SPR` with zero arena fragmentation, dramatic boss music switch, slow-motion KO, and Stage Clear fanfare)
- **Authentic Audio (15.734 kHz ESP8266 APU):**
  - 4-song `UZM1` Genesis industrial-techno soundtrack (Title, Stage 1, Boss Shiva, Stage Clear) streamed directly from ESP8266 Flash
  - 8 authentic extracted SoR3 Z80 DPCM combat SFX (hits, heavy slam, whoosh, jump/dodge, breakable smash, pickup chime, KO yell) played from ESP8266 Flash (`0 B` Arena DRAM)

---

## Controls (SNES Controller — P1 & P2)

| Button | Action |
|---|---|
| **D-Pad** | 8-way movement (`Left`/`Right` double-tap to **Dash**, `Up`/`Down` double-tap to **Dodge Roll**) |
| **B** | Attack / 3-Hit Combo / Pick up item / Use weapon / Grapple Knee Strike |
| **A** | Jump (press **B** in air for **Jump Kick**) / Grapple Vault |
| **Y** | **Special Attack** (Defensive Special; hold `Left`/`Right` + `Y` for Offensive Special) |
| **X** | **Back Attack** |
| **L** | Quick **Dodge Roll** shortcut |
| **R** | Quick **Blitz Attack** shortcut |
| **START** | Start / Confirm Fighter / Pause (P1) / **Drop-In 2P Co-op** (P2) |

---

## Technical Architecture

- **Video (`128×96` scanline-doubled `128×192`, 16-color 4bpp):**
  - Cycle-exact `TIMER1_COMPA_vect` in [`src/video_4bpp.S`](src/video_4bpp.S) (`1,820` cycles/scanline, `LOCK_TCNT1_392`, exact `9.000` cycles/pixel across 16×8px groups).
  - True SPI RAM double buffering (`FB0 = 0x0000`, `FB1 = 0x2000`, `64 B/row`). Even active lines stream `FB_front` directly to `PORTC` while caching to SRAM; odd active lines replay SRAM while simultaneously writing a decoded back-buffer row to `FB_back` with zero SPI bus contention.
  - Inline branch-free UART RX catching every 72 cycles across active lines + main-loop draining during horizontal/vertical blanking -> **0 ESP overruns and 0 AVR RX overruns** at `1,789,772` baud (`27.00 FPS` measured in 2P Boss Shiva combat).
- **ESP8266 Coprocessor Offline Max-DRAM Budget (`< 50 KiB`):**
  - `26.5 KiB` Arena (`27,136 B`) holding active tiles, tilemaps, 4×6 HUD font, props/weapons, P1 hero sheet, P2 hero sheet, and active enemy sheet (`SLOT_ENEMY_SPR` hot-swapped in-place for Boss Shiva).
  - `128×96` `PACKED_4BPP + KEEP_PREV` dirty-RLE framebuffer (`12,288 B`) + 8-voice `ADPCM4_FAST16` APU (`UZM1` + Flash `PCM8` SFX).
- **AVR Memory Footprint:**
  - **Program Flash:** `30,618 B` (`46.7%` of 64 KiB)
  - **SRAM:** `3,072 B` (`75.0%` of 4 KiB -> `1,024 B` free stack)

---

## Building & Automated Verification

```bash
# Re-extract assets from Streets of Rage 3 (USA).md (only needed if modifying assets)
python3 tools/extract_sor3_assets.py

# Compile AVR firmware and pack single-file UZESOR3.UZE
make

# Run full headless cuzebox-ex verification suite (cold SD->Flash boot,
# 2P Co-op gameplay, Boss Shiva hot-swap, live audio PWM capture,
# 120-field overrun/FPS benchmark, warm MCU_RESET ST_HIT, and ResidentBootloader=1)
python3 tools/test_live.py
```
