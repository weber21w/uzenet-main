# UzeNet Bootloader 6 (`BL6 v6.0`) Documentation

**Bootloader 6 (BL6)** is a next-generation Uzebox bootloader that fits inside the standard **4 KiB ATmega644 boot sector (`0xF000–0xFFFF`)** while preserving 100% of the **Bootloader 5 / BootLib ABI** (`Bootld_Request()`, `0xB007 0x10AD` signature, and full 60 KiB game flash protection).

By pairing a lightweight AVR thin-client with the **UzeNet ESP8266** (`BL6-RPC v1`), Bootloader 6 delivers a full graphical ROM launcher, live online game catalog & auto-updater with Official/WIP and category filters, upper-flash `[ONLINE]` ROM caching on 2/4 MiB ESP8266 modules, live UzeNet online players browser with one-click join and spectate, live NTP clock & Wi-Fi RSSI telemetry, built-in System Diagnostics / Link Test / Quick Wi-Fi Setup OSK / LAN Room toggle, 15.734 kHz PCM UI audio & music, SNES Mouse + PS/2 Keyboard support, 11 themes (including `UZENET.UZE` 1:1 compatibility and custom RGB332 colors), Delta + LZ4 LAN Dev Push over Wi-Fi, return-to-shell integration (e.g., UNOS), and game-customizable SPI RAM loading screens — all with **zero static ESP8266 DRAM** when a game is running.

---

## 1. Highlights & Comparison with Bootloader 5

| Capability | Bootloader 5 | Bootloader 6 (`BL6 v6.0`) |
|---|---|---|
| AVR Boot Flash Footprint | 4 KiB (`0xF000–0xFFFF`) | 4 KiB (`0xF000–0xFFFF`), signature `0xB007 0x10AD`, version `0x6000` |
| BootLib Chainload Compatibility | Full | **100% compatible** (`Bootld_Request`, `res_sd_struct`, `0xFF90`/`0xFFAA`) |
| AVR–ESP Link & Reset | — | **`1.79 Mbps` UART with hardware PA7 VBlank flow-pause**, 160 MHz ESP turbo, and **`~16.7 ms` `PD1` UART BREAK warm soft-reset** (preserves Wi-Fi, saved TLS, and DRAM handoff buffers) |
| Display Mode | 38×24 `6×8` RAM font, 16×16 icon | Same 1:1 38×24 `6×8` seamless RAM font + 16×16 RGB332 icon + **`18×10` RGB332 mouse cursor** + live status bar NTP clock & Wi-Fi RSSI bars |
| Input Devices | SNES Joypad | **SNES Joypad + hot-plug SNES Mouse + Uzebus PS/2 Keyboard** (with A–Z/0–9 type-to-jump and mixed-case Wi-Fi OSK) |
| Audio | Simple SFX | **15.734 kHz 8-bit PCM** streamed over all 262 scanlines (OFF / SFX / MUSIC) |
| Themes | `UZENET.UZE` SD theme | `UZENET.UZE` 1:1 auto-load + **10 built-in presets + live Custom RGB332 editor** |
| Online Catalog & Auto-Update | No | **Built-in `[ONLINE]` tab** (`RUCAT3` / Tunnel 5): filter by **Official / WIP / All** and **Games / Apps / Emulators**, play directly, save/update to SD, or instant-relaunch from **2/4 MiB `UZFC` upper-flash cache** |
| Online Players & Quick Join | No | **Built-in `[LIVE]` tab** (`RULIV1`): see who is online and press `A` to **Join** or **Spectate** full rooms with warm TLS handoff |
| Built-in System Tools | No | **Zero-reboot Link Test, PKI status, Last Crash viewer/clear, Quick Wi-Fi Setup OSK, and LAN Room SoftAP toggle** right inside Settings |
| LAN Dev Push (PC → Uzebox) | No | **Built-in HTTP push on port `6060`** via `bl6_push.py` with **persistent 256 B Delta skip** and **LZ4 block compression** |
| Shell Return / Auto-Handoff | No | **Binary `COPROC_CMD_SYS_CTL`** one-shot return, sticky Boot Shell (`UNOS.UZE`), and `BL6_BOOT` handoff (zero custom `AT+UN*` commands) |
| Wear-Safe Flash Progress | Open vs. filled blocks | **Matched vs. written cell glyphs (`BL_BAR_MATCH=1`)** + **full custom SPI RAM loading screens** |
| Chainload Speed Options | Fixed 4.25 s delay + SD CRC | Configurable in Settings (**Safe Delay** default OFF, **SD CRC** toggleable) |
| Offline / No-ESP8266 Mode | Native SD menu | Auto-boots `UN_TOOL.UZE` from SD + full local BootLib `Bootld_Request()` support |

---

## 2. How Startup & Booting Works

At power-on or reset (`0xF000`):

1. **Warm ESP8266 Soft-Reset (`PD1` BREAK) & Input Window (~0.75 s / 45 frames)**:
   - BL6 drives a `~16.7 ms` low **UART BREAK** pulse on `PD1` (`TXD`) instead of hard-resetting the ESP8266 via `PD3`, cleanly waking the ESP8266 back to command/BL6 mode while **preserving Wi-Fi association, saved TLS sessions, and DRAM handoff buffers**.
   - Simultaneously, BL6 checks for any held joypad button or PS/2 keyboard key (masking out bits `12..15` so an attached SNES Mouse never triggers false button holds).
   - **Holding any button/key** forces entry into the Bootloader 6 menu (canceling auto-boot and return-to-shell).
2. **Fast App Auto-Boot**:
   - If flash is non-blank and `EEPROM[0x0016]` is `1` (normal auto-boot), BL6 jumps directly to `0x0000` with zero delay.
   - If `EEPROM[0x0016]` is `0` (menu) or `2` (return-to-ROM armed), or flash is blank, BL6 enters the loader.
3. **ESP8266 Probe & PA7-Gated High-Speed Upgrade (`BL6-RPC v1`)**:
   - AVR sends `0x1B 'B' 'L' '6'` at `9600` baud (up to ~4 s max for cold ESP boot; `< 1` frame when warm).
   - ESP8266 lazily allocates `UnBoot6Host`, acquires 160 MHz CPU turbo, and replies `0x1B 'U' 'N' <baud_cfg> <flags>`.
   - When the AVR advertises `BL6_FLAG_PA7_FLOW` (hardware open-drain `PA7` VBlank flow-pause), the host upgrades the link via `OP_SET_BAUD (0x0A)` to **`1,789,772` baud (`1.79 Mbps`)** with zero UART overruns on real hardware (falling back automatically to `99,432` baud for legacy peers).
   - If no ESP8266 responds, AVR falls back to mounting SD and flashing `UN_TOOL.UZE` (or shows compact offline error messages: `NO SD`, `NO UN_TOOL.UZE`, or `ERR`).
4. **Handoff & Return Dispatch**:
   - If a one-shot launch target (`SYS_BL6_BOOT`) is armed in ESP DRAM (SD file, `@U:/NAME.UZE` inside UNOSFS, or an 8-byte online catalog `room_rom_id`), BL6 launches it immediately.
   - If a return target (`SYS_BL6_RETURN` one-shot RAM or sticky Boot Shell such as `UNOS.UZE`) is armed and no button was held, BL6 reloads that ROM automatically.
   - Otherwise, the interactive BL6 menu opens.

---

## 3. Navigation & Controls

Bootloader 6 has three main browser tabs (`[SD]`, `[ONLINE]`, `[LIVE]`) plus the **Settings** overlay, **Custom RGB** editor, **System Info / Diagnostics** view, and **Quick Wi-Fi Setup OSK**.

### SNES Joypad

| Input | `[SD]` Tab | `[ONLINE]` Tab | `[LIVE]` Tab | Settings / Sub-views |
|---|---|---|---|---|
| **Up / Down** | Move selection | Move selection | Move selection | Move item / RGB channel / OSK row |
| **Left / Right** | Page / directory | Page list | Page list | Change value / adjust color / OSK col |
| **L / R** | Switch tabs (`SD` / `ONLINE` / `LIVE`) | Switch tabs | Switch tabs | Cycle OSK case (`abc` / `ABC` / `123`) |
| **A** | Run `.UZE` / open folder | Direct Play (cache / stream + boot) | **Join** or **Watch (Spectate)** | Toggle / open sub-view / OSK key |
| **B** | Parent directory | Back | Back | Close Settings / back / OSK backspace |
| **X** | Toggle Favorite (up to 12) | **Save / Update to SD** | — | OSK connect / Diag link test |
| **Y** | Filter (`ALL` / `FAV`) | Cycle **Official / WIP / All** & **Category** filter (or re-sync) | Refresh online players | Diag clear crash |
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
| **Enter / Space / Numpad Enter** | Confirm / Run / Join / Watch (`A`) |
| **Esc / Backspace** | Back / Parent directory (`B`) / OSK backspace |
| **Tab / F1** | Right (`Right`) |
| **F2 / F10 / `` ` ``** | Open / Close Settings (`Select`) |
| **F3 / F5 / `/` / Numpad `/`** | Filter / Sync / Refresh (`Y`) |
| **F4 / `=` / Numpad `*` / Numpad `+`** | Favorite / Save to SD (`X`) |
| **`A–Z`, `0–9`** | **Type-to-jump** in lists, or direct mixed-case ASCII typing in **Quick Wi-Fi Setup OSK** |

---

## 4. Tabs, Telemetry & Built-in Tools

### Status Bar Telemetry
The header displays real-time **Wi-Fi RSSI signal bars** (from `COPROC_SYS_WIFI_INFO`) and a live **`HH:MM` clock** driven by the ESP8266's persisted NTP UTC clock and configured timezone.

### `[SD]` — Local SD Card Browser
- Browses FAT16/FAT32 root and subdirectories (up to 4 levels deep), reading `.UZE` headers (title, author, year) and `16×16` RGB332 game icons.
- **Favorites**: Press `X` to star up to **12** games (persisted in ESP8266 NVS), and `Y` to toggle `ALL` / `FAV` filtering.
- **Smart Wear-Saving Flash**: Every 256-byte AVR flash page is compared before programming; identical pages are skipped without erasing/writing. With `BL_BAR_MATCH=1` (default), skipped/matching segments draw a distinct striped rail while newly written segments draw solid fill.

### `[ONLINE]` — UzeNet ROM Catalog, Filters & Upper-Flash Cache
- Fetches the official UzeNet ROM catalog over Room Tunnel 5 (with automatic HTTPS `RUCAT3` and `/api/roms` fallback) and compares remote builds and `.UZE` header CRC32 (`@0x14E` vs. `rom_crc`) against your SD card so same-size rebuilds are accurately marked `UPD`.
- **Official / WIP & Category Filters**: Filter the catalog by release tier (**Official**, **WIP/Experimental**, or **All**) and category (**All**, **Games**, **Apps**, **Emulators**) using metadata stamped in both Tunnel 5 and `RUCAT3` (`r[21]`).
- **Instant Local SD Boot & 2/4 MiB `UZFC` Upper-Flash Cache**: When an `[ONLINE]` ROM matches your SD card (`OK`), pressing **`A`** boots directly from SD with zero download. Otherwise, on 2 MiB and 4 MiB ESP8266 modules, launching an `[ONLINE]` ROM caches its verified image in upper SPI flash (`UZFC`) so subsequent launches boot instantly with zero HTTP/Tunnel transfer.
- Press **`A`** to play (local SD when `OK`, otherwise `UZFC` cache or live stream), or **`X`** to save/update the `.UZE` file onto your SD card (with verified `CMD25` multi-block `OP_SD_WRITE`).

### `[LIVE]` — Live Online UzeNet Players (Join & Spectate)
- Fetches `RULIV1` live presence data (auto-refreshes every ~10 s while viewing the tab; press `Y` to refresh immediately) showing online users, active games, and room occupancy.
- Press **`A`** on any player to **Join** an open room — or **Watch (`SPECTATING GAME`)** when a room is full — using a warm TLS handoff so the target game launches directly into the match.

### Settings Overlay (15 Options)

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
| **Boot Shell** | `BL6 MENU` / `UNOS.UZE` | Sticky return shell (`SYS_BL6_RETURN`): boots directly into UNOS on power-on/reset unless a button is held. |
| **Presence** | `SHOW` / `HIDE` | Controls whether your console appears in UzeNet Live (`SHOW` default ON; also configurable in `UN_TOOL.UZE` and UNOS Settings). |
| **LAN Room** | `OFF` / `ON` | Toggles the ESP8266 local SoftAP LAN Room host (`COPROC_SYS_ROOM_CTL`) without leaving BL6. |
| **System Info** | `DIAG / TEST` | Opens **System Info & Diagnostics**: live IP/RSSI/firmware build ID, PKI certificate status, Last Crash viewer/clear, and **zero-reboot Link Test** (`COPROC_SYS_LINK_TEST`). |
| **Wi-Fi Setup** | `JOIN AP` | Opens the **Quick Wi-Fi Setup OSK** (full mixed-case PS/2 keyboard or SNES joypad SSID + password entry via `COPROC_SYS_WIFI_JOIN`). |

---

## 5. LAN Dev Push, Remote Control & Debugging (`:6060`)

Developers can flash ROMs, write SD files, capture pixel-exact screenshots, inspect live heap/UART telemetry, inject input, tune `TCP_WND`, and update the AVR bootloader over Wi-Fi without swapping SD cards or attaching an ISP programmer using [`bl6_push.py`](tools/bl6_push.py) and [`bl6_ctl.py`](../../custom-firmware/tools/bl6_ctl.py) (zero external dependencies — Python 3 stdlib only):

1. Open Bootloader 6 **Settings** → set **LAN Push: `ON (:6060)`** and note the LAN IP shown at the bottom of the Settings window (e.g., `192.168.1.42`).
2. Push or inspect from your PC:

```bash
# Fast direct flash (<= 60 KiB ROM, zero SD card writes, auto LZ4 + Delta skip):
python3 client-programs/Bootloader6/tools/bl6_push.py 192.168.1.42 build/game.uze

# Wait automatically for the Uzebox to reset into BL6 (great for Makefile `make run`):
python3 client-programs/Bootloader6/tools/bl6_push.py 192.168.1.42 build/game.uze --wait

# ROM with extra data / SD tail (> 60 KiB): save to SD + boot:
python3 client-programs/Bootloader6/tools/bl6_push.py 192.168.1.42 build/UNOS.UZE --save UNOS.UZE

# Live hardware telemetry, PNG screenshots, debug log, input injection, SD push & hands-free ESP/AVR OTA:
python3 custom-firmware/tools/bl6_ctl.py --host 192.168.1.42 status
python3 custom-firmware/tools/bl6_ctl.py --host 192.168.1.42 shot /tmp/bl6.png --scale 2
python3 custom-firmware/tools/bl6_ctl.py --host 192.168.1.42 push build/UNOS.UZE --sd UNOS.UZE --no-boot
python3 custom-firmware/tools/bl6_ctl.py --host 192.168.1.42 fw-update build/esp-at.bin
python3 custom-firmware/tools/bl6_ctl.py --host 192.168.1.42 bl-update thin-fit.hex --bootjacker BJTOV5.UZE
```

- **Persistent Delta Skip**: While `LAN Push` is enabled, the ESP8266 tracks CRC16 fingerprints of every 256-byte AVR flash page flashed via LAN Push and skips unchanged pages over UART on subsequent iterations, cutting incremental build–flash–run cycles to a fraction of a second.
- **Chunked LZ4 Compression**: `bl6_push.py` auto-detects `"lz4":1` from `GET /s` (or can be forced with `--lz4`) and sends LZ4-compressed 512 B blocks (`Z:1` + `U:<raw_len>`) decompressed on-ESP by `coproc_lz4_decompress_block`, shrinking Wi-Fi payloads by ~40–60%.
- **Full Remote Debugging & OTA Guide**: For the complete `:6060` HTTP API (`/s`, `/scr`, `/log`, `/in`, `/buf`, `/p`, `/sd`, `/bl`, `/fw`), live `TCP_WND` profiling, 23-second direct ESP8266 OTA (`POST /fw`) and binary `COPROC_CMD_FW_OTA`, SPI RAM `BJMB` hands-free bootloader updates, and automated hardware regression testing, see **[LAN_DEBUGGING.md](LAN_DEBUGGING.md)**.
- The listener is **only active while the Uzebox is inside Bootloader 6 with LAN Push enabled** — never during gameplay (and draws a brief `LAN CONTROL` indicator on screen during remote control).

---

## 6. Developer Reference (Games, Shells & Firmware)

### Custom Game Loading Screens (`'B','S'` SPI RAM Mailbox)
Games with **128 KiB SPI RAM** can display a full custom loading screen (custom fonts, text above/below the bar, 16-color per-scanline gradients, `16×16` RGB332 icon/logo, matched-vs-written glyphs, 4-frame animated leading tip, and skippable post-flash hold) immediately before calling BootLib's `Bootld_Request()`.
- See the complete guide: [CUSTOM_LOADING.md](CUSTOM_LOADING.md)
- Drop-in C header: [uzenet_bar.h](include/uzenet_bar.h)

### Binary Coprocessor Control (`COPROC_CMD_SYS_CTL`)
Bootloader 6 and UzeNet client programs control BL6 preferences, shell return, handoff, presence, and diagnostics exclusively over binary **`COPROC_CMD_SYS_CTL`** (zero custom `AT+UN*` commands; stock ESP-AT remains completely untouched):

| Subcommand | Persistence | Purpose |
|---|---|---|
| `COPROC_SYS_BL6_RETURN` | RAM (one-shot) or NVS (sticky) | Arms return-to-ROM on next reset (`sticky=0` RAM-only with 0 flash writes; `sticky=1` NVS Boot Shell such as `UNOS.UZE`). |
| `COPROC_SYS_BL6_BOOT` | RAM-only (0 flash writes) | Hands off a launch target on reboot: SD filename (`"GAME.UZE"`), UNOSFS file (`"@U:/GAME.UZE"`), or 8-byte online catalog `room_rom_id`. |
| `COPROC_SYS_BL6_THEME` | ESP NVS (change-checked) | Queries or updates BL6 custom RGB332 colors (`fg`, `bg`, `accent`). |
| `COPROC_SYS_BL6_PRESENCE` | ESP NVS (change-checked) | Queries or sets online presence visibility (`1` = `SHOW`, `0` = `HIDE`). |
| `COPROC_SYS_BL6_PUSH` | ESP NVS (change-checked) | Queries or toggles LAN Dev Push (`:6060`). |
| `COPROC_SYS_WIFI_INFO` / `JOIN` | ESP NVS | Queries live STA IP/SSID/RSSI or joins an access point. |
| `COPROC_SYS_LINK_TEST` | Runtime | Runs zero-reboot mutual-TLS (`:34567`) + Room ping verification. |
| `COPROC_SYS_ROOM_CTL` | Runtime | Toggles local SoftAP LAN Room host mode. |
| `COPROC_SYS_NET_BUF_CTL` | Runtime | Queries (`flags=0xFF`) or sets runtime lwIP `TCP_WND` profile (`0`=`4320`, `1`=`2880`, `2`=`7200`, `3`=custom `1440..8640`) & `AT+USEROTA` timeout without Wi-Fi disconnect. |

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
   - Use **Tools → Firmware → Update UzeNet FW** to install the latest UzeNet ESP8266 firmware (includes the BL6 thin-client host, Coprocessor, and UMX1 while keeping your Wi-Fi settings and certificate).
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
