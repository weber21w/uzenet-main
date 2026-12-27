# UzeNet Local LAN Room (Same-Router STA & Offline SoftAP)

UzeNet custom firmware (`CONFIG_UN_LAN_ROOM`) lets up to **4 Uzeboxes** play any UzeNet UART v4 multiplayer game locally—either **over an existing Wi-Fi router** or **completely offline with no router at all**—with **0 extra bytes of AVR ROM code**.

Every v4 game that uses standard `UM_START` matchmaking (such as *Tower of Rubble EX* and *MegaBomber*) automatically works on LAN through its normal **`UZENET`** menu option.

---

## Player Guide

### 1. Playing with NO Wi-Fi Router (Offline SoftAP Mode)

Use this at conventions, meetups, road trips, or anywhere without a Wi-Fi router:

1. **Enable LAN Room in Bootloader 6 (on every Uzebox)**
   - Power on into Bootloader 6 and press **`SELECT`** to open **Settings**.
   - Scroll to **LAN ROOM** and press **`A`** once to select **`AUTO`**.
   - *(Tip: To avoid two consoles pressing `UZENET` at the exact same moment in `AUTO`, stagger entry by ~1 second—or explicitly set **`HOST`** on one console and **`JOIN`** on the others.)*
2. **Launch the same game on every Uzebox** and select **`UZENET`** from the game's title menu (no SSIDs, passwords, or IP addresses to enter).
3. **Host console starts automatically**
   - The first console sees no router IP, shows **`LAN: SCANNING SOFTAP...`**, and scans Wi-Fi channel 6 (~0.4 s) for a game-specific SSID (`UZN-<8-hex-hash>-<slot>`).
   - Finding no existing host, its ESP8266 switches to **SoftAP mode** (`192.168.4.1`, WPA2-PSK deterministically derived from the game's 19-byte `UM_START` config and room slot), launches the built-in `UrRoomCore` room server, and enters the game's normal **UzeNet Lobby** (**`LAN SOFTAP HOST READY`**).
4. **Joining consoles connect automatically (up to 3 peers, 4 players total)**
   - Each joining console scans channel 6 (**`LAN: SCANNING SOFTAP...`**), discovers the host's `UZN-<hash>-<slot>` SoftAP, and connects using the matching derived WPA2 password (**`LAN: JOINING WIFI...`**).
   - Once DHCP assigns an IP, the joining ESP fetches its authenticated 68-byte room ticket from `192.168.4.1:43810` (**`LAN: OPENING ROOM...`**) and drops straight into the host's lobby.
5. **Play & Rematch**
   - Players press **`START`** to Ready up and play at full 60 Hz deterministic lockstep directly over the host's SoftAP.
   - Leaving a match and re-entering the lobby reuses the active SoftAP and Wi-Fi association without kicking peers off Wi-Fi or re-scanning.
   - Online-only services such as `UM_SCORES` fail quietly while offline without interrupting gameplay.
6. **Returning to Normal Home Wi-Fi**
   - All LAN Wi-Fi changes use `WIFI_STORAGE_RAM`, so saved home router credentials in ESP flash are **never modified or erased**.
   - Either **power-cycle** the Uzeboxes or set **LAN ROOM → OFF** in Bootloader 6 (which restores the saved Wi-Fi mode and triggers `esp_wifi_connect()`).

### 2. Playing on the Same Wi-Fi Router (Same-Router STA Mode)

When consoles are already connected to the same home or local Wi-Fi router (STA mode, with a valid router IPv4 address):

- **`HOST`** stays on the existing router Wi-Fi (never switches to SoftAP), binds `UrRoomCore` on TCP/UDP port `43810`, and answers local UDP broadcast discovery probes (`UNLP`) with its router LAN IP (`UNLB`).
- **`JOIN`** broadcasts `UNLP` on port `43810` for ~900 ms. If a matching host replies on the router, it joins over the router without touching Wi-Fi; otherwise it falls back to joining the game's SoftAP.
- **`AUTO`** broadcasts `UNLP` for ~600 ms. If a matching host replies, it joins over the router; if nobody replies, it promotes itself to a same-router STA host immediately.
- **Benefits**: Consoles stay connected to the router—so `UM_SCORES`, BL6 LAN Push (`:6060`), and internet access keep working alongside local low-latency multiplayer.

---

## Modes & Controls

| Mode Value | Name | Behavior |
| :---: | :--- | :--- |
| `0` | `UNROOM_MODE_OFF` | Normal online UzeNet play (LAN room stopped, 0 B host RAM allocated). |
| `1` | `UNROOM_MODE_HOST` | Host on existing STA IP if connected to a router; otherwise host SoftAP (`192.168.4.1`). |
| `2` | `UNROOM_MODE_JOIN` | Probe same-router STA first; if none found (or offline), join matching SoftAP. |
| `3` | `UNROOM_MODE_AUTO` | Same-router STA probe → join or STA host; offline → ch-6 SoftAP scan → join or SoftAP host. |

- **Bootloader 6 Settings**: `BL6_SYS_ACT_ROOM_TOGGLE` cycles `OFF (0) → AUTO (3) → HOST (1) → JOIN (2) → OFF (0)`.
- **Programmatic Control**: Binary `COPROC_SYS_ROOM_CTL` (opcode `14` in `include/uzenet_coproc.h`) queries (`flags=0xFF`) or sets (`flags=mode`, optional `data[0]=slot` in `0..9`, default `0`).

---

## Firmware Architecture & Wire Protocol

### Discovery & Room Framing (Port `43810`)
- **SoftAP SSID & WPA2-PSK**: Deterministically derived from the 19-byte `UM_START` config (`ROM_ID[8]` + `compat[4]` + `flags/seats/width`) and `slot` (`0..9`) via `ur_core_derive_ssid()` (`UZN-<HEX8>-<slot>`) and `ur_core_derive_psk()` (16-char hex). Games with different ROM IDs or compatibility hashes will never collide.
- **Same-Router UDP Discovery** (defined in `include/un_room_core.h` / `src/un_room_core.c`):
  - **Probe (`UNLP`, 24 bytes)**: `['U','N','L','P', slot, config[19]]`
  - **Beacon (`UNLB`, 30 bytes)**: `['U','N','L','B', slot, config[19], host_ip[4], port_le[2]]`
  - Byte `0` is `'U'` (`0x55`, top bits `01`), so probes/beacons never collide with UV3 game packets (top bits `11`).
- **Ticket Exchange & Gameplay**:
  - Joining peer sends the standard 25-byte `UR_OPEN` over TCP to `<host_ip>:43810` and receives the standard 68-byte `UNCT` ticket.
  - Gameplay uses the exact same UV3 authenticated UDP protocol (`un_room_core.c` ↔ `un_client.c`) as `uzenet.us`.

### Non-Blocking Design & Zero-Copy Host Path
- **No worker stalls**: STA probe, targeted channel-6 SoftAP scan, STA association/DHCP wait (`esp_wifi_sta_get_ap_info` + `tcpip_adapter_get_ip_info`), client TCP ticket exchange (`2.5 s` cap), and 2-slot host TCP `accept()` + incremental `recv()` (`1.5 s` cap) all run non-blockingly inside `un_lan_room_tick()`.
- **Zero-copy local host**: On the host console, `UrClient ↔ UrRoomCore` packets bypass `127.0.0.1` lwIP loopback through a 16-slot ring buffer inside the lazily allocated `UlrHost` struct (0 B static DRAM when LAN mode is `OFF`).
- **Warm `UM_CANCEL` reuse**: Exiting a match in offline LAN mode resets `UrRoomCore` without waiting for an online TLS link or bouncing SoftAP, preserving fast AVR session reconnects.
- **Automatic `UM_STATUS_TEXT` v2**: `un_lan_room.inc` overrides the weak `ue_lan_status_text()` hook in `src/un_endpoint.c` while `UC_IDLE` / `UC_TICKET`:
  - `LAN: FINDING HOST...` (STA broadcast probe)
  - `LAN: SCANNING SOFTAP...` (offline ch-6 SoftAP scan)
  - `LAN: JOINING WIFI...` (associating to host SoftAP + waiting for DHCP)
  - `LAN: OPENING ROOM...` (non-blocking TCP ticket exchange)
  - `LAN HOST READY` / `LAN SOFTAP HOST READY`
  - `LAN: NO HOST FOUND` (timeout / failure)

### Source Files & Tests
- Portable core & discovery codec: `custom-firmware/include/un_room_core.h`, `custom-firmware/src/un_room_core.c`
- ESP8266 LAN state machine & zero-copy host ring: `custom-firmware/firmware/un_lan_room.inc`
- Transport & worker integration: `custom-firmware/firmware/un_net.inc`, `custom-firmware/firmware/un_esp.inc`, `custom-firmware/src/un_endpoint.c`
- Bootloader 6 toggle & sys-ctl: `custom-firmware/firmware/un_boot6.inc`, `custom-firmware/firmware/un_sys_ctl.inc`, `custom-firmware/src/un_boot6_host.c`
- Host regression suite (run via `custom-firmware/tools/check.py` or standalone with ASan/UBSan): `custom-firmware/tests/test_lan_room.c`, `custom-firmware/tests/test_room_core.c`
