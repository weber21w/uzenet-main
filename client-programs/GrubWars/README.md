# GrubWars

A **16-color hardware-scrolling destructible bitmap artillery game** for the **Uzebox** (ATmega644 + 128 KiB SPI RAM + UzeNet ESP8266 Coprocessor), inspired by classic Worms 2 gameplay with an original 16-weapon arsenal, procedural terrain biomes, 160 MHz coprocessor AI, and deterministic UzeNet PA7 lockstep multiplayer.

## Architecture

### 1. Hardware-Scrolling 16-Color 4bpp Video Mode (`videoModeGW/`)
- **160×208 viewport** at exact 1,820 CPU clocks/scanline (9 clocks/pixel, dual 256 B RGB332 palette LUTs) paired with the 15,734 Hz double-buffered PCM sound synthesizer (`gw_audio.c` + `scanlineMixer/soundMixerUOSBuffered.s`).
- **3 cycle-exact display bands**:
  - **Top HUD (`160×24`, fixed @ Bank 0 `0x0000`)**: Team Red/Blue HP bars, turn timer, and animated wind gauge.
  - **Scrolling Battlefield (`320×160`, 2× viewport width @ Bank 0 `0x1000` live + Bank 1 `0x1000` clean mirror)**: Zero-CPU hardware horizontal panning via `gw_cam_x_bytes` (`0..80` = `0..160` px).
  - **Bottom HUD (`160×24`, fixed @ Bank 0 `0x0800`)**: Active grub name, selected weapon, ammo, fuse/fuel/power charge bar, and action banners.
- **Exact 1-bit Destructible Collision Mask**: `320×160 / 8 = 6,400 B` mirrored in SPI RAM Bank 1 (`0x8000`) and ESP8266 `VM_DATA` for pixel-exact crater destruction, girder building, slope climbing, and AI trajectory simulation.

### 2. UzeNet ESP8266 Coprocessor Integration (`gw_coproc.c`, `gw_terrain.c`, `vm/gw_ai_vm.c`)
Designed to stay strictly within real ESP8266 PA7 online DRAM (~23 KiB / 28 KiB heap):
- **PA7 (`0x7E`) + Coprocessor (`0xA5`) Mux**: Hardware-hardened open-drain `PA7`/`PD3` binary entry at `894,886 bps` (`447K`/`149K` fallback, standalone `AT+COPROC` fallback, `<= 48 B` PA7 TX chunks).
- **Procedural Terrain (`COPROC_CMD_PROC_GEN`, `0x19`)**:
  - `Meadow Isles` (`COPROC_PROC_FBM_NOISE`)
  - `Magma Cavern` (`COPROC_PROC_CAVE_CA` — enclosed cavern roof & floor)
  - `Frost Crags` (`COPROC_PROC_VORONOI`)
  - `Iron Bunker` (`COPROC_PROC_BSP_ROOMS`)
- **Packed 4bpp Sky Rendering (`COPROC_FB_FLAG_PACKED_4BPP`)**: Renders 4 horizontal `320×40` (`6,400 B`) bands with `COPROC_FB_OP_GRAD_RECT` + `COPROC_FB_OP_CIRCLE` clouds and streams directly into SPI RAM.
- **160 MHz Tactical AI (`vmcc` Bytecode VM)**: Compiled from `vm/gw_ai_vm.c` (`4,176 B` code, `7,080 B` data including the synchronized `6,400 B` destructible collision mask). Evaluates melee/direct-LOS shots, open-sky airstrikes, wind+gravity ballistic trajectories, water-knockoff bonuses, and friendly-fire avoidance across 3 skill tiers (`Recruit`, `Veteran`, `Ace`).
- **Explosion Debris (`COPROC_CMD_PHYS_BATCH`, `0x18`)**: Gravity + wind particle physics for blast sparks and shrapnel.
- **Lockstep Verification (`COPROC_CMD_STATE_HASH`, `0x0D`)**: FNV-1a turn-boundary sync hash check across 2P UzeNet PA7 `"GRUBWARS"` rooms (`gw_net.c` + `un_minimal_avr.S`).

## 16-Weapon Original Arsenal

| # | Weapon | Role |
| :-: | :--- | :--- |
| 1 | **Thumper Tube** | Wind-affected rocket launcher |
| 2 | **Seeker Dart** | Target-picking homing missile |
| 3 | **Pinecone Pop** | Bouncing grenade (1–5s fuse) |
| 4 | **Shrapnel Pod** | 5-way bouncing cluster bomb |
| 5 | **Bouncy Melon** | Super-bouncy 5× mega-cluster bomb |
| 6 | **Double Buck** | 2-shot hitscan shotgun with sharp knockback |
| 7 | **Rattle Ripper** | 10-round rapid-fire spray gun |
| 8 | **Uppercut Blst** | Close-range flaming rising launch punch |
| 9 | **Red Stick** | Drop-and-run 5s fuse mega-dynamite |
| 10 | **Snap Disc** | Armed proximity land mine |
| 11 | **Sky Carpet** | Targeted 5-bomb wind-drifting airstrike |
| 12 | **Flame Bore** | Terrain-carving tunnel blowtorch |
| 13 | **Steel Plank** | Place destructible horizontal/vertical steel girder |
| 14 | **Grapple Line** | Overhead grapple hook & swing rope |
| 15 | **Puff Pack** | Fuel-limited thruster jetpack |
| 16 | **Sacred Bell** | Harmonic chime + colossal shockwave blast |

## Controls (SNES Joypad)

- **D-Pad Left / Right**: Walk (auto-climbs slopes up to 5 px) / move cursor
- **D-Pad Up / Down**: Aim crosshair (`-75°..+75°`)
- **A**: Hold to charge & fire (or activate instant/utility weapon)
- **B**: Forward hop (`Up + B`: high backflip) / release Grapple Line
- **Y**: Open / close 16-Weapon Arsenal Grid
- **X**: Cycle grenade fuse (`1–5s`) / rotate Steel Plank (`HORIZ`/`VERT`)
- **L / R**: Pan scrolling camera across the 320 px battlefield
- **SELECT**: Snap camera back to active grub
- **START**: Toggle audio mute (in-match) / start match (title)

## Building & Verification

```bash
make -C default clean && make -C default
python3 tests/test_grubwars_live.py
```

Produces `default/GrubWars.UZE` (~46.2 KiB Flash / ~3.46 KiB SRAM, 0 warnings, Bootloader 5/6 safe). Verified end-to-end in headless `cuzebox-ex` with real-ESP8266 28 KiB online heap limits (`ready=1, pa7_mux=1, vm_ready=1, uos_spi_faults=0, coproc_errs=0`, live 160 MHz VM AI execution, crater carving, scrolling, and 16-weapon UI).
