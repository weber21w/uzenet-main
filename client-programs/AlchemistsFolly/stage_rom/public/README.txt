# Alchemist's Folly (`ALCHEMST.UZE`)

**Alchemist's Folly** is a grounded, **100% non-magical** Diablo 2-inspired isometric action RPG built for **Uzebox (ATmega644 @ 28.64 MHz) + 128 KiB SPI RAM + UzeNet ESP8266 Coprocessor**.

There is no magic or supernatural fantasy — every ability, status effect, and item is rooted in **alchemy, pyrotechnics, electrostatic/voltaic engineering, clockwork mechanics, metallurgy, and martial combat**, against realistic human and giant adversaries.

## Playable Classes (No Magic)

| Class | Role | 4 Grounded Abilities (`1`–`4` / `L` & `R`) |
| :--- | :--- | :--- |
| **Alchemist** | Pyrotechnics & Chemistry | **1. Naphtha Firebomb** (Greek-fire AoE + burn) · **2. Vitriol Acid Vial** (corrosive pool + armor melt) · **3. Cryo-Brine Flask** (endothermic slow spray) · **4. Quicklime Flash** (blinding stun + haste) |
| **Artificer** | Voltaics & Clockwork | **1. Voltaic Arc Coil** (Leyden-jar chain lightning) · **2. Clockwork Repeater** (triple bolt fan) · **3. Pneumatic Shock-Lance** (steam knockback beam) · **4. Clockwork Sentry** (automated dart turret) |
| **Vanguard** | Iron & Heavy Steel | **1. Broadsword Cleave** (wide steel sweep) · **2. Buckler Bash** (shield charge + stun + guard) · **3. Francisca Axe** (piercing hurled axe) · **4. Forge-Horn Warcry** (adrenaline ATK/SPD rally for self & Co-op ally) |

## World Zones & Realistic Adversaries

- **Zone 0 — Ironhearth Camp (Town Sanctuary):** Campfire hub with **Apothecary** (free heal + buy Health Salves & Reagent Flasks), **Blacksmith** (forge Weapons & Armor), **Alchemical Crucible** (distill tonics & upgrade catalysts), and the Eastern Waystone Gate.
- **Zone 1 — Outlaw Borderland:** **Brigands**, **Wild Savages**, **Crossbow Mercenaries** · Boss: **Warchief Krag**.
- **Zone 2 — Foundry Catacombs:** **Barbarian Berserkers**, **Rogue Pyrotechs**, **Ironclad Marauders** · Boss: **Master Ignis**.
- **Zone 3 — Highland Giant Stronghold:** **Ironclads**, **Barbarians**, **16×24 Hill Giants** · Final Boss: **Goliath the Iron-Crowned**.
- **Zone 4 — The Iron Crucible (2–8P PvP Arena):** Octagonal stone colosseum with tactical pillars, explosive naphtha barrels, and arena pickups for up to 8-player last-standing UzeNet PvP rounds.

## Controls (Joypad + SNES Mouse + PS/2 Keyboard)

| Action | SNES Joypad | SNES Mouse | PS/2 Keyboard |
| :--- | :--- | :--- | :--- |
| Move / Aim | D-Pad (8-way) | Left-Click in world | `WASD` / Arrows |
| Primary Attack | `Y` | Left-Click enemy | `Space` / `J` |
| Active Skill (`1`–`4`) | `B` | Right-Click | `K` / `F` |
| Select Skill | `L` / `R` | Click HUD slot `1`–`4` | `1`–`4` |
| Interact / Loot / Talk | `A` | Left-Click item/NPC | `G` / `Enter` |
| Health Salve / Reagent Flask | `X` / `L+X` | Click Left / Right Orb | `Q` / `E` |
| Automap / Pack & Craft / Stats | `SELECT` (cycles) | — | `M` (`Tab`) / `I` / `C` |
| Pause / Close Overlay | `START` | — | `Esc` |

## Architecture & Hardware Budget

- **ATmega644:** `57.5 KiB` Flash (`87.8%`, `<= 61,440 B`), `3,761 B` SRAM (`91.8%`), cycle-exact `128×96` (doubled to `128×192` NTSC) 16-color packed-4bpp SPI-RAM double-buffered video kernel (`src/video_4bpp.S`) with inline zero-drop 3.58 Mbaud UART catch and 15,734 Hz PWM audio.
- **ESP8266 Coprocessor (physical 29,696 B heap-safe):** `6,400 B` arena (`32` isometric tiles, `32×32` zone map, `42` sprites, `4×6` font) + `128×96` packed-4bpp `DIRTY_RLE` (with automatic `RLE` fallback) + 8-voice APU playing a 4-song dark-medieval UZM1 ProTracker soundtrack cached in ESP8266 flash (`0 B` ESP DRAM) + simultaneous `COPROC_CMD_UMX_IO` UzeNet networking supporting **2–8 simultaneous players** (`"alchem"` platform in `uzenet-emunet/emunet_server.py`, with `C_START_MATCH` & `S_STEP_INPUTS_N`).

## Building & Testing

```bash
# Build ALCHEMST.uze (regenerates assets if needed)
PATH=/home/datastream/toolchains/avr-gcc-7.3/bin:$PATH make clean all

# Single-player headless CUzeBoxEX verification (Title, Town, Inventory, Borderland Combat):
python3 tools/test_alchem_headless.py

# Live 2-instance CUzeBoxEX UzeNet UMX1 PvP Duel Arena verification:
python3 tools/test_alchem_netplay_2p.py
```
