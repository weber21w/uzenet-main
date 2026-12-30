# UzeNetIRC

A full-featured **80-column RFC 1459 / 2812 IRC client** for the **Uzebox** (ATmega644) built on:

- **Video Mode 80 (`80x28` CP437 code tiles)** with a 28-row per-scanline RGB332 Display List (`m80_dlist[28]`) for independent per-row foreground/background colors, CP437 box-drawing overlays, and a toggleable 16-column right-side nick sidebar.
- **128 KiB SPI RAM (`23LC1024`, Banks 0 & 1)** for deep multi-window scrollback, sorted channel nick lists, command history, `/list` caching, and TCP rings.
- **UzeNet ESP8266 Coprocessor** (`weber21w/uzenet-main` custom firmware):
  - Pure-binary **PA7 handshake** (no fragile AT text parsing)
  - **`COPROC_CMD_SET_BAUD`** -> **596,591 bps** (`UBRR0=2, U2X0=0`, 480 cyc/byte, 0.07% ESP error) synchronized cleanly to Mode 80's 38-scanline VBlank window
  - **`COPROC_CMD_UMX_IO`** over UMX1 authenticated UDP:
    - **Stream 4 (`UMX_SVC_TELNET = 0x08`)**: outbound raw TCP IRC (`host:port`) to `uzenet.us:6667`, `irc.libera.chat:6667`, or any RFC 1459 server
    - **Stream 2 (`UMX_SVC_CHAT = 0x06`)**: automatic real-time NTP wall-clock sync (`[HH:MM]` timestamps)
  - **`COPROC_CMD_STATE_HASH`**: ESP8266 hardware TRNG for unique default `Uze####` nicknames
  - **`COPROC_CMD_FLASH_INFO / LOAD / WRITE`**: persistent user configuration saved in the ESP's 4 MiB flash store
- **Dual Input**: auto-probed **Uzebus PS/2 Keyboard** (Port 2) + **SNES Controller** (Port 1/2) with full On-Screen Keyboard (OSK) and overlay menus.
- **Inline Audio Mixer**: non-blocking channel 0 chimes for mention highlights, private messages, connect events, and errors.

---

## Building

Requires `avr-gcc`, `avr-objcopy`, `avr-size`, and Uzebox `packrom` (`../../../bin/packrom`):

```bash
make -C demos/UzeNetIRC/default
```

Build footprint (Bootloader 5/6 safe, `<= 61,440 B` Flash):
- **Flash**: ~60.9 KiB / 61,440 B
- **AVR SRAM**: ~3.3 KiB / 4,096 B (~795 B stack headroom)

---

## 128 KiB SPI RAM Memory Map

| Address Range (17-bit) | Size | Purpose |
| --- | ---: | --- |
| `0x00000 .. 0x14FFF` | 86,016 B | 8 windows x 128 scrollback lines x 84 B (`style`, `flags`, `len`, 80 chars) |
| `0x15000 .. 0x153FF` | 1,024 B | 8 windows x 128 B metadata (`name`, `topic`, `modes`) |
| `0x15400 .. 0x16FFF` | 7,168 B | 7 channel windows x 64 sorted nicks x 16 B (`~ & @ % +` rank + alpha) |
| `0x17000 .. 0x183FF` | 5,120 B | 32-entry input history (`32 x 160 B`) |
| `0x18400 .. 0x1A3FF` | 8,192 B | 128-entry `/list` channel browser cache (`128 x 64 B`) |
| `0x1A400 .. 0x1B3FF` | 4,096 B | Raw TCP IRC RX ring buffer |
| `0x1B400 .. 0x1BBFF` | 2,048 B | Raw TCP IRC TX ring buffer |
| `0x1BC00 .. 0x1BFFF` | 1,024 B | Ignore list (32 x 16 B) + custom highlight keywords (32 x 16 B) |
| `0x1C000 .. 0x1FFFF` | 16,384 B | Free expansion / persistent config staging |

---

## Controls

### PS/2 Keyboard
| Key | Action |
| --- | --- |
| `Enter` | Send message / execute `/command` |
| `Tab` | Cycle nick completion or `/command` completion |
| `Up` / `Down` | Input history |
| `PgUp` / `PgDn` | Scroll chatback (128 lines per window) |
| `Alt+1` .. `Alt+8` | Switch active window (Status, Channels, Queries) |
| `F1` | Help overlay |
| `F2` | Server Bookmarks overlay |
| `F3` | Toggle 16-column Nick Sidebar |
| `F4` | `/list` Channel Browser overlay |
| `F5` | Cycle RGB332 color theme (4 built-in themes) |
| `F6` | Toggle On-Screen Keyboard (OSK) |
| `F7` | Quick Command Palette |
| `F8` | Quick Connect / Disconnect |
| `Ctrl+A` / `Ctrl+E` / `Ctrl+U` | Jump start / end / clear input line |

### SNES Controller (Fully Playable Without Keyboard)
| Button | Action |
| --- | --- |
| `A` | Open On-Screen Keyboard (or Confirm inside overlays) |
| `B` | Close overlay / jump back to live bottom of scrollback |
| `X` | Focus Nick Sidebar (`Up`/`Down` select user, `A` for PM / WHOIS / CTCP PING / Ignore) |
| `Y` | Open Quick Command Palette (Join, `/list`, Names, Nickbar, Theme, Timestamps, Sound, Save Flash, Disconnect) |
| `Start` | Open Server Bookmarks (`uzenet.us`, Libera, OFTC, EFnet, Rizon, Localhost, Custom, Offline Demo) |
| `Select` | Open `/list` Channel Browser (`Y` to refresh, `A` to join) |
| `L` / `R` | Previous / Next window tab |
| `D-Pad Up` / `Down` | Scrollback (in chat) or navigate cursor (in overlays/OSK) |

In the **On-Screen Keyboard (OSK)**: `A` types key, `Y` backspace, `X` space, `Select` Shift, `Start` submits the message directly.

---

## Slash Commands

`/connect [host[:port]]`, `/disconnect [msg]`, `/quit [msg]`, `/demo`, `/nick <name>`, `/join <#chan>`, `/part [#chan] [msg]`, `/msg <target> <text>`, `/query <nick>`, `/notice <target> <text>`, `/me <action>`, `/topic [text]`, `/names [#chan]`, `/whois <nick>`, `/who [mask]`, `/mode <args>`, `/kick <nick> [reason]`, `/invite <nick> [#chan]`, `/away [msg]`, `/list [filter]`, `/ignore [nick]`, `/unignore <nick>`, `/hl <word>`, `/clear`, `/close`, `/win <1-8>`, `/nicks`, `/ts`, `/sound`, `/theme [0-3]`, `/hub <ip[:port]>`, `/save`, `/raw <line>`, `/help`.

Built-in protocol features: auto-`PONG` + round-trip lag meter, `433` nick-in-use fallback, CTCP `ACTION`/`VERSION`/`PING`/`TIME`, mIRC color stripping, mention highlighting + chime, and interactive **Offline Demo** mode (`/demo` or Bookmark #8).

---

## Connecting & Testing

### Connecting to `uzenet.us` or Public IRC Networks
UzeNetIRC connects over the UzeNet UMX1 UDP hub (`19991`, configured via UNTool `SAVETRANSLINK` or `/hub ip:19991`). Stream 4 (`UMX_SVC_TELNET`) on `unos_radio_server.py` dials outbound TCP to any IRC server (`uzenet.us:6667`, `irc.libera.chat:6667`, `irc.oftc.net:6667`, `127.0.0.1:6667`, etc.).

> Note on `uzenet.us:6667`: `uzenet-main/uzenet-irc/setup-ngircd.sh` provides the `ngIRCd` setup script for port `6667` (not installed automatically by `install-uzenet-core.sh`). Once `setup-ngircd.sh` is run on the server, Bookmark #1 (`UzeNet IRC — uzenet.us:6667`) connects directly. Public servers (`irc.libera.chat:6667`, `irc.oftc.net:6667`, etc.) work immediately through the UMX1 hub.

### Running the Automated End-to-End Test (CUzeBoxEX)
```bash
python3 demos/UzeNetIRC/tests/test_irc_e2e.py
```
This spins up a real RFC 1459 Python IRC server on `127.0.0.1:6667` + `unos_radio_server.py` on `127.0.0.1:19991` + headless `CUzeBoxEX` running `UzeNetIRC.uze`, verifying 128K SPI RAM, PA7 coprocessor @ 596,591 bps, TRNG, 4 MiB Flash store, NTP clock sync, live IRC join/topic/names/highlights/CTCP, controller OSK message transmission, and `/list` caching.
