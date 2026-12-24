# UzeNet Bootloader 6 (`BL6 v6.0`) Documentation

**Bootloader 6 (BL6)** is a next-generation Uzebox bootloader that fits inside the standard **4 KiB ATmega644 boot sector (`0xF000–0xFFFF`)** while preserving 100% of the **Bootloader 5 / BootLib ABI** (`Bootld_Request()`, `0xB007 0x10AD` signature, and full 60 KiB game flash protection).

By pairing a lightweight AVR thin-client with the **UzeNet ESP8266** (`BL6-RPC v1`), Bootloader 6 delivers a full graphical ROM launcher, live online game catalog & auto-updater, live UzeNet online players browser with one-click join, 15.734 kHz PCM UI audio & music, SNES Mouse + PS/2 Keyboard support, 11 themes (including `UZENET.UZE` 1:1 compatibility and custom RGB332 colors), LAN Dev Push over WiFi, return-to-shell integration (e.g., UNOS), and game-customizable SPI RAM loading screens — all with **zero static ESP8266 DRAM** when a game is running.

---

## 1. Highlights & Comparison with Bootloader 5

| Capability | Bootloader 5 | Bootloader 6 (`BL6 v6.0`) |
|---|---|---|
| AVR Boot Flash Footprint | 4 KiB (`0xF000–0xFFFF`) | 4 KiB (`0xF000–0xFFFF`), signature `0xB007 0x10AD`, version `0x6000` |
| BootLib Chainload Compatibility | Full | **100% compatible** (`Bootld_Request`, `res_sd_struct`, `0xFF90`/`0xFFAA`) |
| Display Mode | 38×24 `6×8` RAM font, 16×16 icon | Same 1:1 38×24 `6×8` seamless RAM font + 16×16 RGB332 icon + **`18×10` RGB332 mouse cursor** |
| Input Devices | SNES Joypad | **SNES Joypad + hot-plug SNES Mouse + Uzebus PS/2 Keyboard** (with A–Z/0–9 type-to-jump) |
| Audio | Simple SFX | **15.734 kHz 8-bit PCM** streamed over all 262 scanlines (OFF / SFX / MUSIC) |
| Themes | `UZENET.UZE` SD theme | `UZENET.UZE` 1:1 auto-load + **10 built-in presets + live Custom RGB332 editor** |
| Online Catalog & Auto-Update | No | **Built-in `[ONLINE]` tab** (`RUCAT3` / Tunnel 5): play directly or save/update to SD |
| Online Players & Quick Join | No | **Built-in `[LIVE]` tab** (`RULIV1`): see who is online and press `A` to join their game |
| LAN Dev Push (PC → Uzebox) | No | **Built-in HTTP push on port `6060`** via `bl6_push.py` (`< 0.5 s` direct flash, 0 SD writes) |
| Shell Return / Auto-Handoff | No | **`AT+UNRETURN`** (1-shot RAM or sticky Boot Shell like `UNOS.UZE`) & **`AT+UNBOOT`** |
| Wear-Safe Flash Progress | Open vs. filled blocks | **Matched vs. written cell glyphs (`BL_BAR_MATCH=1`)** + **full custom SPI RAM loading screens** |
| Chainload Speed Options | Fixed 4.25 s delay + SD CRC | Configurable in Settings (**Safe Delay** default OFF, **SD CRC** toggleable) |
| Offline / No-ESP8266 Mode | Native SD menu | Auto-boots `UN_TOOL.UZE` from SD + full local BootLib `Bootld_Request()` support |

---

## 2. How Startup & Booting Works

At power-on or reset (`0xF000`):

1. **ESP8266 Reset & Input Window (~0.75 s / 45 frames)**:
   - BL6 pulses ESP8266 reset (`PD3`) for 1 frame and checks for any held joypad button or PS/2 keyboard key (masking out bits `12..15` so an attached SNES Mouse never triggers false button holds).
   - **Holding any button/key** forces entry into the Bootloader 6 menu (canceling auto-boot and return-to-shell).
2. **Fast App Auto-Boot**:
   - If flash is non-blank and `EEPROM[0x0016]` is `1` (normal auto-boot), BL6 jumps directly to `0x0000` with zero delay.
   - If `EEPROM[0x0016]` is `0` (menu) or `2` (return-to-ROM armed), or flash is blank, BL6 enters the loader.
3. **ESP8266 Probe (`BL6-RPC v1`)**:
   - AVR sends `0x1B 'B' 'L' '6'` at `9600` baud (up to ~4 s max for cold ESP boot; `< 1` frame when warm).
   - ESP8266 lazily allocates `UnBoot6Host` and replies `0x1B 'U' 'N' <baud_cfg>`, upgrading the link to **`99,432` baud** (overrun-proof on ESP8266 hardware) or **`1,789,772` baud** (in emulation).
   - If no ESP8266 responds, AVR falls back to mounting SD and flashing `UN_TOOL.UZE` (or shows compact offline error messages: `NO SD`, `NO UN_TOOL.UZE`, or `ERR`).
4. **Handoff & Return Dispatch**:
   - If `AT+UNBOOT` was armed in ESP RAM (SD file, `@U:/NAME.UZE` inside UNOSFS, or an 8-byte online catalog `room_rom_id`), BL6 launches it immediately.
   - If `AT+UNRETURN` is armed (one-shot RAM or sticky Boot Shell such as `UNOS.UZE`) and no button was held, BL6 reloads that ROM automatically.
   - Otherwise, the interactive BL6 menu opens.

---

## 3. Navigation & Controls

Bootloader 6 has three main browser tabs (`[SD]`, `[ONLINE]`, `[LIVE]`) plus the **Settings** overlay and **Custom RGB** editor.

### SNES Joypad

| Input | `[SD]` Tab | `[ONLINE]` Tab | `[LIVE]` Tab | Settings / Custom RGB |
|---|---|---|---|---|
| **Up / Down** | Move selection | Move selection | Move selection | Move item / RGB channel |
| **Left / Right** | Page / directory | Page list | Page list | Change value / adjust color |
| **L / R** | Switch tabs (`SD` / `ONLINE` / `LIVE`) | Switch tabs | Switch tabs | — |
| **A** | Run `.UZE` / open folder | Direct Play (flash + boot) | **Join Game** (local or stream) | Toggle / enter Custom RGB / back |
| **B** | Parent directory | Back | Back | Close Settings / back |
| **X** | Toggle Favorite (up to 12) | **Save / Update to SD** | — | — |
| **Y** | Filter (`ALL` / `FAV`) | Sync online catalog | Refresh online players | — |
| **Select** | Open Settings | Open Settings | Open Settings | Close Settings |

### SNES Mouse (Hot-Plug Supported)
- Plug a SNES Mouse into Port 1 or Port 2 (even after boot) — BL6 automatically detects it, shows the `18×10` RGB332 pointer cursor, and allows pointing/clicking list items, tabs, and settings.
- In **CUzeBoxEX**, the host mouse cursor automatically hides inside the emulator window when a game/bootloader uses the SNES Mouse (controlled by **Hide Host Pointer**, default ON).

### Uzebus PS/2 Keyboard

| Key(s) | Action |
|---|---|
| **Arrow Keys** | Up / Down / Left / Right |
| **Page Up / Page Down** | Previous / Next tab (`L` / `R`) |
| **Home / End** | Jump to first / last entry in list |
| **Enter / Space / Numpad Enter** | Confirm / Run / Join (`A`) |
| **Esc / Backspace** | Back / Parent directory (`B`) |
| **Tab / F1** | Right (`Right`) |
| **F2 / F10 / `` ` ``** | Open / Close Settings (`Select`) |
| **F3 / F5 / `/` / Numpad `/`** | Filter / Sync / Refresh (`Y`) |
| **F4 / `=` / Numpad `*` / Numpad `+`** | Favorite / Save to SD (`X`) |
| **`A–Z`, `0–9`** | **Type-to-jump** directly to the next ROM/player starting with that character |

---

## 4. Tabs & Features

### `[SD]` — Local SD Card Browser
- Browses FAT16/FAT32 root and subdirectories (up to 4 levels deep), reading `.UZE` headers (title, author, year) and `16×16` RGB332 game icons.
- **Favorites**: Press `X` to star up to **12** games (persisted in ESP8266 NVS), and `Y` to toggle `ALL` / `FAV` filtering.
- **Smart Wear-Saving Flash**: Every 256-byte AVR flash page is compared before programming; identical pages are skipped without erasing/writing. With `BL_BAR_MATCH=1` (default), skipped/matching segments draw a distinct striped rail while newly written segments draw solid fill.

### `[ONLINE]` — UzeNet ROM Catalog & Auto-Updater
- Fetches the official UzeNet ROM catalog (`RUCAT3` / Room Tunnel 5) and compares remote builds/CRCs against your SD card.
- Press **`A`** to stream and boot a ROM directly into AVR flash, or **`X`** to save/update the `.UZE` file onto your SD card (with verified multi-sector `OP_SD_WRITE`).

### `[LIVE]` — Live Online UzeNet Players
- Fetches `RULIV1` live presence data (auto-refreshes every ~10 s while viewing the tab; press `Y` to refresh immediately) showing online users and what game/room they are in.
- Press **`A`** on any player to **Join Game**: if the ROM is on your SD card, BL6 boots it immediately; otherwise BL6 streams it from the online catalog and boots you straight in.

### Settings Overlay (12 Options)

| Setting | Options (Default) | Description |
|---|---|---|
| **Auto-Boot** | `LAST GAME` / `MENU` | Whether normal power-on boots the last flashed game or opens the BL6 menu (`EEPROM[0x0016]`). |
| **Auto-Update** | `OFF` / `ON` | Automatically checks for newer builds of official ROMs when online. |
| **Theme** | **11 presets** (`UZENET.UZE` / `UZENET BLUE`) | Auto-loads `UZENET.UZE` SD theme if present, or choose `UZENET BLUE`, `BOOTLOADER`, `CHILL`, `RAVE`, `SNOW`, `D3THADD3R`, `CRT AMBER`, `UZEBOX`, `NEUTRAL`, or `CUSTOM RGB`. |
| **UI Audio** | `OFF` / `SFX` / `MUSIC` | 15.734 kHz 8-bit PCM sound effects and background music streamed from the ESP8266. |
| **Custom RGB** | `EDIT COLORS` | Live 9-channel RGB332 editor for Foreground, Background, and Accent R/G/B values. |
| **1-ROM Boot** | `OFF` / `ON` | Automatically boots if only a single `.UZE` exists on the SD card. |
| **LAN Push** | `OFF` / `ON (:6060)` | Enables the opt-in HTTP ROM push listener on TCP port `6060` while in the BL6 menu (displays your Uzebox's LAN IP in the footer). |
| **Safe Delay** | `OFF` / `ON (4.25S)` | Restores BL5's 4.25-second runaway-reflash delay on `Bootld_Request()` (`EEPROM[0x0017]` bit 0). |
| **SD CRC** | `ON` / `OFF (FAST)` | Toggles SD sector CRC16 checking (`OFF` runs SD SPI at 14.3 MHz for faster loading; `EEPROM[0x0017]` bit 1). |
| **Online Sync** | `SYNC NOW` | Manually refreshes the online ROM catalog. |
| **Boot Shell** | `BL6 MENU` / `UNOS.UZE` | Sticky return shell (`AT+UNRETURN="UNOS.UZE",1`): boots directly into UNOS on power-on/reset unless a button is held. |
| **Presence** | `SHOW` / `HIDE` | Controls whether your console appears in UzeNet Live (`SHOW` default ON; also configurable in `UN_TOOL.UZE` and UNOS Settings). |

---

## 5. LAN Dev Push (PC → Uzebox Hardware Over WiFi)

Developers can flash and run `.UZE` builds straight from a PC terminal or `Makefile` without swapping SD cards using [`bl6_push.py`](tools/bl6_push.py) (zero external dependencies — Python 3 stdlib only):

1. Open Bootloader 6 **Settings** → set **LAN Push: `ON (:6060)`** and note the LAN IP shown at the bottom of the Settings window (e.g., `192.168.1.42`).
2. Push from your PC:

```bash
# Fast direct flash (<= 60 KiB ROM, zero SD card writes, < 0.5 s):
python3 client-programs/Bootloader6/tools/bl6_push.py 192.168.1.42 build/game.uze

# Wait automatically for the Uzebox to reset into BL6 (great for Makefile `make run`):
python3 client-programs/Bootloader6/tools/bl6_push.py 192.168.1.42 build/game.uze --wait

# ROM with extra data / SD tail (> 60 KiB): save to SD + boot:
python3 client-programs/Bootloader6/tools/bl6_push.py 192.168.1.42 build/UNOS.UZE --save UNOS.UZE
```

The listener is **only active while the Uzebox is inside Bootloader 6 with LAN Push enabled** — never during gameplay.

---

## 6. Developer Reference (Games, Shells & Firmware)

### Custom Game Loading Screens (`'B','S'` SPI RAM Mailbox)
Games with **128 KiB SPI RAM** can display a full custom loading screen (custom fonts, text above/below the bar, 16-color per-scanline gradients, `16×16` RGB332 icon/logo, matched-vs-written glyphs, 4-frame animated leading tip, and skippable post-flash hold) immediately before calling BootLib's `Bootld_Request()`.
- See the complete guide: [CUSTOM_LOADING.md](CUSTOM_LOADING.md)
- Drop-in C header: [uzenet_bar.h](include/uzenet_bar.h)

### ESP8266 AT Control Commands (`9600` baud)

| Command | Persistence | Purpose |
|---|---|---|
| `AT+UNRETURN="ROM.UZE"` | **RAM-only** (0 flash writes) | One-shot return: next reset reloads `ROM.UZE` instead of the BL6 menu (unless a button is held). |
| `AT+UNRETURN="ROM.UZE",1` | ESP NVS | Sticky Boot Shell: every normal boot loads `ROM.UZE`. Send `AT+UNRETURN=""` to clear. |
| `AT+UNRETURN?` | Query | Returns `+UNRETURN:"<rom>",<sticky>`. |
| `AT+UNBOOT="<target>"` | **RAM-only** (0 flash writes) | Hands off a launch target on reboot: SD filename (`"GAME.UZE"`), UNOSFS file (`"@U:/GAME.UZE"`), or 8-byte online catalog `room_rom_id`. |
| `AT+UNTHEME=<fg>,<bg>,<acc>` | ESP NVS (change-checked) | Syncs BL6 custom RGB332 colors (`0..255` each). |
| `AT+UNPRESENCE=<0\|1>` | ESP NVS (change-checked) | Sets online presence visibility (`1` = `SHOW`, `0` = `HIDE`). |
| `AT+UNPUSH?` | Query | Returns `+UNPUSH:<0\|1>` (LAN Push enabled state). |

### ATmega644 Flash, SRAM & EEPROM Map
- **Bootloader Flash (`0xF000–0xFFFF`, 4,096 B)**:
  - `0xF002..0xF005`: BootLib signature `0xB007 0x10AD`
  - `0xF006..0xF007`: Version word `0x6000`
  - `0x0000..0xEFFF`: `240 × 256 B` (`61,440 B`) application flash (BL6 refuses to overwrite `>= 0xF000`).
- **BL6-RPC AVR SRAM (`0x0100–0x0FFF`, active only inside BL6)**:
  - `0x0100–0x04FF`: `ram_font[1024]` (`8 rows × 128` `6×8` glyphs, row-interleaved)
  - `0x0500–0x088F`: `vram[912]` (`38 × 24`)
  - `0x0890–0x094F`: `linecol[192]` (per-scanline `(fg << 4) | bg`)
  - `0x0950–0x096F`: `pal_fg[16]` + `pal_bg[16]`
  - `0x0970–0x097F`: `ui_ctrl[16]`
  - `0x0A00–0x0AFF`: `icon_buf[256]` (`16×16` RGB332)
  - `0x0B00–0x0BB3`: `cur_buf[180]` (`18×10` RGB332 mouse cursor window)
  - `0x0C00–0x0DFF`: `audio_buf[512]` (15.734 kHz 8-bit PCM ring)
  - `0x0E00–0x0FFF`: `res_sd_sector[512]` (AVR-private SD sector buffer, protected from ESP writes)
  - `0x10E9–0x10FF`: BootLib `res_sd_struct`
- **ATmega644 EEPROM**:
  - `0x0016`: Boot mode (`0` = stay in BL6 menu, `1` = boot flashed app, `2` = return-to-ROM armed)
  - `0x0017`: BL6 option flags (`0xA0` magic high nibble; bit 0 = `SAFE_DELAY`, bit 1 = `NO_SD_CRC`)

---

## 7. Installing, Building & Testing

### Installing on Real Uzebox Hardware
1. Download the latest **`UN_TOOL.UZE`** from [https://uzenet.us/roms.html#uzenet-tool](https://uzenet.us/roms.html#uzenet-tool) and copy it to your SD card root.
2. Run `UN_TOOL.UZE` on your Uzebox:
   - Use **Tools → Firmware → Update UzeNet FW** to install the latest UzeNet ESP8266 firmware (includes the BL6 thin-client host, Coprocessor, and UMX1 while keeping your WiFi settings and certificate).
   - Use **Tools → Firmware → Install Bootloader 6** (BootJacker) to flash Bootloader 6 safely into `0xF000–0xFFFF`.
   - Use **Tools → Firmware → BL6 privacy / shell** to configure Presence (`SHOW`/`HIDE`) and sticky Boot Shell (`BL6 Menu` vs `UNOS.UZE`).

### Building & Verifying from Source
```bash
cd client-programs/Bootloader6/default
make check-thin            # Builds 4096 B thin-fit.hex + runs layout, video cycle & AVR unit checks
```
Build option: `BL_BAR_MATCH=1` (default ON) enables matched-vs-written progress bar glyphs (`111` vs `112`); pass `BL_BAR_MATCH=0` to disable.

### Testing in Emulation
- **CUzeBoxEX**: Bootloader 6 is built in and enabled by default (or pass `-b 6` explicitly; `-b 5` selects legacy Bootloader 5).
- **Web Emulator**: Try Bootloader 6 live in your browser at [https://uzenet.us/try/](https://uzenet.us/try/).
