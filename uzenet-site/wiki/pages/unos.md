# UzenetOS (UNOS) — Build 6 (Console Hub)

**UzenetOS (UNOS)** is a SymbOS-class **288×216** (4+4 split-palette) graphical desktop operating system and **Uzebox Console Hub** accelerated by the **UzeNet ESP8266 Coprocessor** over `1.79 Mbps` UART.

All **30 embedded `.UAP` VM applications** and a **272 KiB in-ROM SD save + `U:/` UNOSFS filesystem** are packed into a single self-contained `UNOS.UZE` (`61,052 B` AVR flash, `3,436 B` SRAM — Bootloader 5/6 safe).

- **Download**: [UNOS.UZE (Official ROM #60)](https://uzenet.us/api/roms/60/download) · [Release Details](https://uzenet.us/downloads/unos-build6/)
- **Try in Browser**: [uzenet.us/try/](https://uzenet.us/try/)
- **Source**: [client-programs/UNOS](https://github.com/weber21w/uzenet-main/tree/main/client-programs/UNOS)

---

## Console Hub Applications (Build 6)

| App | File | Highlights |
|---|---|---|
| **Game Library** | `GAMES.UAP` | Scans SD `.UZE` files, parses real 412-byte `.UZE` headers (title, author, year, mouse/SPI flags), Favorites (`U:/GAMES.CFG`) + All/Fav filter, launches via Bootloader 6 with UNOS progress bar + `AT+UNRETURN="UNOS.UZE"` |
| **UzeNet ROM Store** | `STORE.UAP` | Browses and searches all 89 official UzeNet ROMs over UMX1 Stream 3 with `[INST]` / `[UPD!]` / `[NEW]` CRC32 badges and one-click Get/Play via Bootloader 6 |
| **UzeNet Live** | `LIVE.UAP` | Live online players/rooms (`RULIV1`) and leaderboards (`/api/scores`) with one-click **Join Game** (local SD or BL6 download-and-boot) + clickable **Taskbar Live Pill** (`L<n>` / `!<n>`) |
| **EEPROM Save Manager** | `SAVES.UAP` | Inspects all 62 ATmega644 user EEPROM slots (`2..63`, system blocks `0..1` protected) with local `U:/S<XXXX>.SAV` backup/restore, UzeNet Cloud `H:/SAVES/` upload/download, and two-click wipe (`.SAV` file association) |
| **Unified Settings** | `SETTINGS.UAP` | Single hub for Boot Shell (`UNOS` / `1xRet` / `BL6`), Presence Privacy (`SHOW` / `HIDE`), Flash Warn, UI SFX, Auto-Saver, Timezone, Theme/Wallpaper (synced to BL6), SD Save, FW Check, and Bootloader 6 menu reboot |

## Full Embedded App Suite (30 Apps)
- **Productivity & Tools**: `GAMES`, `STORE`, `LIVE`, `SAVES`, `SETTINGS`, `EDIT` (Text Editor), `PAINT` (`64×36` shapes/fill/spray/dither), `SHEET` (UzeCalc spreadsheet with `=SUM/AVG/MIN/MAX/CNT` + CSV), `CALC`, `IMG` (Net Image & SD BMP viewer), `MON` (System Monitor), `HEXVIEW`, `UZESPY`, `SAVER` (4-mode animated screen saver).
- **Network & Comms**: `CHAT` (Lobby Chat), `IRC` (Live IRC client), `WEB` (Retro Web/Gopher), `TELNET`, `XMODEM`, `YMODEM`, `FNLOBBY` (FujiNet Lobby), plus built-in APU-offloaded **Music / SomaFM Radio**.
- **Games**: `MINES`, `SNAKE`, `SOKOBAN`, `SOLITAIR` (Klondike), `BSHIP`, `FUJITZEE`, `5CARD`, `FUJIRKLE`, `BARRAGE`.

## Controls & Bootloader 6 Integration
- **Mouse / D-pad**: Move pointer; **A / Left-click**: Select, drag windows, resize/snap; **B / Right-click**: Context menu / flag mines; **Start / Esc**: Start Menu; **Select / Alt+Tab**: Switch windows; **PS/2 Keyboard**: Full typing + `Ctrl+C`/`Ctrl+V` global clipboard.
- **Sticky Boot Shell**: Enable **Boot Shell: `UNOS`** in UNOS Settings, Bootloader 6 Settings, or `UN_TOOL.UZE` so your Uzebox boots directly into UNOS on power-on and automatically returns to UNOS whenever you reset out of a launched game (hold any button/key at reset to open Bootloader 6 menu).
