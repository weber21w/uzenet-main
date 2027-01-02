# Binary Provisioning, Zero-AT Policy & Design Decisions

This document records the architectural and protocol design decisions behind UzeNet's **pure-binary provisioning and system control layer** (`COPROC_CMD_SYS_CTL = 0x5A -> 0xDA`), implemented across the ESP8266 custom firmware (`un_sys_ctl.inc`, `un_coproc.inc`) and `UNTool` (build `2026122405+`).

---

## 1. Zero Custom `AT+UN*` Commands (Stock ESP-AT Untouched)

### Decision
Eliminate **every custom `AT+UN*` command** (`AT+UNLINK`, `AT+UNLINKSAVE`, `AT+UNLINKDEL`, `AT+UNDIAG`, `AT+UNCRASH`, `AT+UNBL6`, `AT+UNLAN`, `AT+UNROOM`, `AT+UNMUX`, `AT+UNFAULT`, `AT+COPROC`, etc.) while keeping **100% of stock Espressif ESP-AT commands** (`AT`, `AT+RST`, `AT+CWJAP`, `AT+CIFSR`, `AT+SYSFLASH`, `AT+CIPSTART`, etc.) intact.

### Rationale
- **Protocol fragility**: ASCII AT parsing on an ATmega644 with 256-byte UART RX rings required fragile multi-line prompt matching, escape timing, and line-buffering for every custom command.
- **Flash & maintenance overhead**: Each custom AT command required registration tables, argument parsers (`esp_at_get_para_as_*`), and `snprintf` ASCII formatters in ESP8266 flash plus matching string parsers in AVR flash.
- **Seamless binary entry**: The firmware's idle-UART sniffer (`ucp_probe_byte`) detects a CRC-8-verified 15-byte `COPROC_CMD_PING` (`0xA5 0x01`) frame with `BORROW_NET | AUTO_BORROW` flags directly from AT mode — no `AT+COPROC` text command is needed. When idle, coprocessor buffers consume **0 bytes of static DRAM**.
- **Stock compatibility preserved**: Existing tools, terminals, legacy ROMs, and Espressif reference flows that depend on stock `AT+...` commands continue working unchanged. Only read-only `+UZFW` and lwIP RX-filter `+F`/`+FD` remain outside `SYS_CTL`.

---

## 2. On-ESP PKI Validation & Skip-If-Current (`SYS_PKI_INFO`, `SYS_PKI_WRITE`)

### Problem
Historically, Step 4/5 certificate setup blindly erased and re-flashed `client_ca` (`2,568 B`), `client_cert`, and `client_key` via raw `AT+SYSFLASH` byte streams every time provisioning ran — adding ~8 seconds of UART transfer, unnecessary flash wear, and silent corruption risk if a byte dropped mid-stream (since `AT+SYSFLASH` has no CRC or PEM validation).

### Design
- **`COPROC_SYS_PKI_INFO (op=16, flags=slot 0..2)`**:
  - Reads the named AtPKI partition (`0 = client_ca`, `1 = client_cert`, `2 = client_key`).
  - Validates the `0xF1F1` AtPKI header, item count, and 4-byte-aligned body length.
  - Computes IEEE 802.3 CRC32 using the ESP8266 ROM `crc32_le(0, img, total)` (already linked, zero extra table cost).
  - Parses every PEM certificate (`mbedtls_x509_crt_parse`) or private key (`mbedtls_pk_parse_key` with hardware `esp_fill_random` blinding RNG for mbedTLS v3) **in-place** inside the single `total + 1` buffer by temporarily saving and restoring the trailing byte — zero second heap allocation and full cryptographic verification.
  - Returns a 12-byte packed `coproc_sys_pki_info_t` `{ slot, present, valid_hdr, valid_pem, image_bytes, item_count, crc32 }`.
- **Skip-if-current in `UNTool` (`uzenet_ca.c`)**:
  - Before writing `client_ca`, `UzenetCaInstall()` queries `SYS_PKI_INFO(0)`. If `valid_hdr && valid_pem && image_bytes == size` and the SD/embedded `UZCA.BIN` CRC32 matches `pi.crc32`, UNTool skips erasing and flashing `client_ca` completely (**0 flash wear, ~8 s saved**).
- **`COPROC_SYS_PKI_WRITE (op=17, flags=(sub<<4)|slot)`**:
  - Provides framed binary PKI flashing with three sub-operations:
    - `sub=0 (BEGIN)`: validates total aligned size against partition capacity and erases required 4 KiB sectors.
    - `sub=1 (CHUNK)`: writes 4-byte-aligned chunks (`<= 256 B`) via a 64-byte stack-safe aligned buffer (`ucp_flash_write_aligned`).
    - `sub=2 (COMMIT)`: runs full `ucp_pki_inspect()` readback + optional expected CRC32 check and returns `coproc_sys_pki_info_t`.

---

## 3. Zero-Reboot Saved-Link Verification (`SYS_LINK_TEST = 18`)

### Problem
Previously, Step 5/5 ("Verify saved TLS link") issued **two** full `AT+RST` reboots (~25–40 seconds total):
1. Reboot #1 to prove the saved mutual-TLS link connected and answered `0x37 -> 0x38` + `UNTOOL00` Room `0x36` RSVP.
2. Escape `+++` and Reboot #2 so the `UNTOOL00` Room identity was cleared before handing off to a game.

On mesh routers and slower DHCP networks, rebooting the ESP8266 twice dropped Wi-Fi, DHCP, and NTP twice — causing the majority of user-reported Step 5/5 failures even when the certificates themselves were valid.

### Design
- **`COPROC_SYS_LINK_TEST (op=18)`**:
  - Saves the UzeNet link record via `SYS_LINK_SAVE` as usual, then runs a self-contained mutual-TLS verification **directly inside the ESP8266** while Wi-Fi, DHCP, and NTP stay continuously connected:
    1. Verifies STA IP is up (`stage=1 NO_WIFI` if not).
    2. Loads and mbedTLS-validates `client_ca` (item `1`, runtime root), `client_cert` (item `0`), and `client_key` (item `0`) (`stage=2 BAD_PKI`).
    3. Opens a fresh `esp_tls` mutual-TLS connection to `host:34567` with SNI/CN matching (`stage=3 TLS_FAIL`, capturing exact `tls_err` and `cert_flags`).
    4. Sends raw link ping `0x37` and waits for `0x38` (`stage=4 PING_FAIL`).
    5. Sends the 14-byte cert-only `UNTOOL00` Room probe and verifies the 10-byte `0x36` RSVP (`stage=5 RSVP_FAIL`).
    6. Closes the temporary TLS socket cleanly (`esp_tls_conn_delete`) and zeroes all key/cert heap buffers, returning `stage=0 OK` + `elapsed_ms` + `min_heap` in **~2–3 seconds**.
  - Because the probe ran on a temporary socket and closed cleanly, the saved link stays unclaimed and ready for the next game with **zero `AT+RST` reboots**.
- **Stack Safety Decision**:
  - `un_worker` runs with a **3,072-byte** stack, whereas mbedTLS v3 mutual-TLS handshakes require ~4 KiB.
  - Both `SYS_LINK_TEST` and `SYS_ENROLL` therefore spawn a short-lived **4,608-byte** FreeRTOS worker task (`ucp_run_job`) while `un_worker` yields in 10 ms ticks, reclaiming the entire 4.6 KiB stack immediately on exit.
- **Backward Compatibility**:
  - If `UNTool` talks to older firmware that returns `UNSUPPORTED` for `SYS_LINK_TEST`, `uzenet_assoc.c` falls back cleanly to the legacy reboot-and-ping verification path.

---

## 4. Autonomous On-ESP Enrollment (`SYS_ENROLL = 19`)

### Problem
Previously, invite-code enrollment required **128 KiB SPI RAM** on the Uzebox (to stage the ~4 KiB `UZE2`/`UZP2` TLS response) and moved the newly minted device private key across the UART **twice** (ESP8266 -> AVR SPI RAM -> ESP8266 `AT+SYSFLASH`). Users without SPI RAM could not enroll directly, and any UART glitch during transfer invalidated the credential bundle.

### Design
- **`COPROC_SYS_ENROLL (op=19)`**:
  - AVR sends `{ host_len, req_len, host[], req_line[] }` (e.g., `UZENROLL2 <invite>`).
  - Inside its temporary 4,608-byte TLS worker task, the ESP8266:
    1. Extracts enrollment root CA (`client_ca` item `0`).
    2. Connects via TLS to `host:34568` (automatically falling back to `:34569` on TLS failure).
    3. Sends `<req_line>\n` and reads the framed `UZE2` response into a temporary 4,608-byte heap buffer.
    4. Validates the `UZP2` bundle header (`cert_sz`, `key_sz`), erases and flashes `client_cert` (slot `1`) and `client_key` (slot `2`) directly in ESP flash, and verifies both via **readback IEEE CRC32 + in-place mbedTLS PEM parse** (retrying once automatically on flash verify mismatch).
    5. Explicitly `memset(..., 0)` zeroes the entire credential buffer in RAM before freeing it.
    6. Returns only `{ server_status, pki_verified, name_len, recovery_len, name[], recovery[] }` (~68 bytes) to the AVR.
- **Security & Hardware Benefits**:
  - **Private key never crosses UART** and never touches AVR SRAM, SPI RAM, or SD card.
  - **Zero SPI RAM required** for invite-code enrollment on stock Uzeboxes.
- **Server-Side 60-Minute Enrollment Grace Window**:
  - Complementing on-ESP enrollment, `uzenet-enroll` retains issued `(account, cert_bundle)` responses for a 60-minute retry grace window so transient Wi-Fi interruptions never burn an invite code or leave half-provisioned devices.

---

## 5. Persisted Boot-Time NTP UTC Clock (`uzenet/ntp_utc`)

### Problem
ESP8266 has no battery-backed RTC. After every reset or power cycle, `time()` started at `1970-01-01`. If a saved TLS link or enrollment handshake started before SNTP answered, mbedTLS rejected valid certificates (`BADCERT_FUTURE` / `notBefore`).

### Why NVS Instead of `rtc_data_seg`?
ESP8266's 512-byte RTC user RAM (`rtc_data_seg`) is **512 / 512 bytes full**:

| Record | Size |
|---|---:|
| `un_boot_record` | 20 B |
| `un_close_records` | 112 B |
| `un_failure_records` | 208 B |
| `un_stream_records` | 160 B |
| `un_crash` | 12 B |
| **Total** | **512 / 512 B** |

Rather than evicting crash/failure diagnostics or risking RTC segment overflow, we persist `ntp_utc` (`uint32_t`) in NVS (`uzenet/ntp_utc`):
- **Boot restore (`t = 0 ms`)**: `un_start()` calls `ucp_ntp_load_tz()`, which restores `ntp_utc` (if `>= 1700000000`) and immediately sets the kernel wall clock via `settimeofday()`. Unlike RTC RAM, NVS survives **both soft resets and full power cycles**.
- **Immediate live refresh**: A separate `ucp_ntp_live` flag stays `0` after boot restore so `ucp_ntp_tick()` queries Cloudflare (`162.159.200.1`) / Google (`216.239.35.0`) anycast NTP (zero DNS delay) as soon as Wi-Fi gets an IP, retrying every 15 seconds until a live reply arrives and then refreshing every 6 hours.
- **Zero flash wear**: NVS writes are throttled to at most once every **6 hours** (`21,600 s`), representing < 1,500 NVS writes per year on wear-leveled flash.

---

## 6. Binary Wi-Fi Status & Join (`SYS_WIFI_INFO = 20`, `SYS_WIFI_JOIN = 21`)

- **`SYS_WIFI_INFO (op=20)`**: Returns a single 50-byte `coproc_sys_wifi_info_t` (`connected`, `rssi`, `channel`, `ntp_synced`, `ip4`, `gw4`, `mac[6]`, `ssid_len`, `ssid[32]`), replacing four separate ASCII AT round-trips (`AT+CIFSR`, `AT+CWSTATE?`, `AT+CWJAP?`, `AT+CIPSNTPTIME?`).
- **`SYS_WIFI_JOIN (op=21)`**: Configures STA credentials directly via `esp_wifi_set_storage` (`flags & 1` = flash vs RAM-only), `esp_wifi_set_mode(WIFI_MODE_STA)`, `esp_wifi_set_config`, and `esp_wifi_connect()`.

---

## 7. Flash & AVR Memory Budget Engineering

### ESP8266 1 MiB & 2 MiB Parity
Both factory firmware profiles pass `build_uzenet_dependency.py` strict feature parity (`validate_profile_parity`) with all 5 provisioning features enabled on **both** profiles:

| Profile | App Binary | Slot Capacity | Free Headroom |
|---|---:|---:|---:|
| **2 MiB (dual-slot OTA + LAN Room)** | `893,568 B` | `917,504 B` | `23,936 B` |
| **1 MiB (single-slot)** | `850,240 B` | `851,968 B` | `1,728 B` |

Key space optimizations that achieved 1 MiB fit with zero feature loss:
1. **`FLASH_SLOT (0x53)` dead-code elimination on 1 MiB**: Upper flash cache (`>= 0x200000`) physically cannot exist on 1 MiB chips (`un_coproc.inc` already disabled `UN_COPROC_FLASH_CACHE_ESP8266`). Guarding the unreachable `fslot_*` directory code in `uzenet_coproc.c` under `CONFIG_ESPTOOLPY_FLASHSIZE_1MB` (returning the identical `COPROC_FSLOT_ST_UNSUPPORTED`) reclaimed **~2.2 KiB** while keeping identical `source_sha256` across profiles.
2. **ROM CRC32 & 32-bit tick timers**: Replacing hand-rolled CRC32 and 64-bit `esp_timer_get_time() / 1000LL` (`__divdi3`) with ROM `crc32_le()` and `xTaskGetTickCount() * portTICK_PERIOD_MS`.
3. **Removing dead `AT+UNMUX` ASCII URC emitters**: Eliminating unused `+UNMUXD:`/`+UNMUXE:` formatters in `un_mux.inc` (~350 B).
4. **Shared TLS & reply helpers in `un_sys_ctl.inc`**: Consolidating `ucp_tls_open`, `ucp_tls_io`, `ucp_pki_flash_verify`, `ucp_run_job`, and `ucp_reply` with `__attribute__((noinline))`.

### ATmega644 (`UNTool`) Budget
Every UNTool sub-ROM must fit within the 60 KiB bootloader ceiling (`61,440 B`), maintain `>= 512 B` static SRAM reserve, and maintain `>= 64 B` worst-case static call-graph stack headroom (`verify_flash.py`, `verify_sram.py`, `verify_stack.py`):
- **Zero-copy UART streaming**: `EspCoprocLinkSave` and `EspCoprocEnroll` stream fields directly over UART instead of assembling a `148 B` packet buffer on the AVR stack (saving **220 B** of peak stack).
- **`EspCoprocSysCtl` buffer trim**: Reply buffer sized to `42 B` (largest binary control struct), saving 32 B of stack across every ROM.
- **Mode 80 `Aligned512` hole elimination**: Placing `enroll_verify_finish`, `enroll_on_esp`, and `enroll_install` in `AFTER_M80_TABLES` eliminated 292 B of 512-byte alignment padding before `m80_tilerow_0`, landing `ENROLL.elf` at **`61,186 / 61,440 B`** with **`200 B` stack headroom**.
- **`ESP_AT_ENROLL` parser pruning**: Guarding unused SNTP/IP-string formatting in `esp_at_cmd_enroll.o` reclaimed ~280 B flash and 74 B SRAM in `ENROLL.elf`.
