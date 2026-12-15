# Troubleshooting

Check the main screen's firmware build, Wi-Fi address, saved SSL result and
failure reason separately. A ping proves IP connectivity, not certificate/TLS
readiness. Stock AT firmware can configure Wi-Fi but cannot provide the custom
saved UzeNet link required by Radio.

The main screen updates connection results and shows the age of each check.
Wi-Fi/IP polls require verified AT mode. A live tunnel is checked with a raw
server challenge only; its displayed IP is the last AT snapshot. Unknown
transport pauses polling rather than injecting AT bytes into a possible tunnel.
Use **WiFi setup → Y / Reconnect saved WiFi** to reuse the ESP's saved
configuration. It does not read a password, enroll a guest, or rewrite PKI.
After reconnection, **A / MAIN SCREEN** verifies the existing SSL setup.

Startup diagnostics checks a resolved DNS address, an acknowledged TCP
connection and queried TCP socket on port 34567, then an SSL socket and the
nonce-bound Room response. A failure names the last verified stage. A missing
TLS socket does not establish that a certificate expired or negotiation failed.

**X / Rescan** refreshes the AP list inside Wi-Fi setup. Back from the AP list,
password entry, or connection confirmation stays within the Wi-Fi tool.
Choosing **B / Tools** loads the Uzebox main ROM from SD through its bootloader;
that ROM-loading progress is separate from installing ESP8266 firmware.

- **Firmware update did not take:** use **Install Uzenet FW** for migration from
  stock firmware. **Update ESP app** and network OTA are different operations.
  Report the detected flash capacity and exact final installation result.
- **E09 Wi-Fi failure:** note the failed command stage, Result, Join and RX.
  Result 1 means ERROR, 2 means timeout. Join 1 means timeout, 2 password,
  3 AP not found, 4 connection failed. Check the selected SSID, WPA2 password
  and 2.4 GHz availability before repeating enrollment.
- **Saved TLS link not ready:** keep the final reason visible. Credentials can
  remain installed after a failed verification; avoid repeatedly creating guests.
  Use **A / Retry saved SSL** on the main screen first. This repeats the
  connection proof without enrolling another guest or writing credentials.
  **Y / Register / replace credentials** is separate. Open **Tools → Startup
  diagnostics** or request Remote Help if the retry still fails.
- **AT mode unavailable:** the primary action opens diagnostics. Report the
  transport mode and recent trace, rather than assuming certificates were lost.
- **Screen cropped:** builds default to a three-character inset across the UI.
  Use **Tools → Display calibration**, Left/Right to preview, **A** to save
  or **B** to cancel. The saved inset survives power cycles and helper launches.
  `UI_TEXT_SHIFT=0..6` sets the build default; the usable width shrinks to fit.

The SPI RAM trace stores numeric stages/results and timestamps, firmware ID,
Wi-Fi failure details and changes between UNKNOWN, AT, TUNNEL and ROM modes.
It does not retain Wi-Fi passwords, command arguments, certificate keys or raw
UART text. Helper handoffs preserve the trace; removing power does not.
Remote Help can relay the trace during an approved support session. Its original
expiry remains in force across reconnects. **End Remote Help** clears consent.

SD diagnostic export is optional: it writes only an already allocated correctly
sized diagnostic file. It is never required for setup or ordinary ROM use.
See [device and diagnostic tools](../DEVICE_TOOLS.md) for further details.

Use **Repair saved SSL** when Wi-Fi and the existing certificate should work but
saved transport settings are wrong. Read and confirm the target server. It checks
DNS resolution with an IPv4 response and TCP connection evidence before saving
SSL settings. It never calls enrollment or writes certificate partitions. If DNS
or TCP is not verified, it stops at that stage; if SSL proof later fails, the
precise TLS/certificate cause may still require server logs. It does not promise
that a missing or expired certificate can be repaired without enrollment.

**Device summary** shows recorded tool/firmware build, IPv4, detected flash,
transport and last SSL result. Missing records say so. It does not treat the
configured/default flash capacity as a measured value. **X** opens Remote Help,
which relays the same safe trace records. The snapshot may be older than the
current network state; use MAIN SCREEN for live checks and their timestamps.

## Installer stop summary

Report the reason, stage, detected flash/ID, and mutation status from the final
screen. This screen remains until Continue; a brief progress display is not a
success indication. Before mutating commands are sent, it explicitly reports
**NO FLASH CHANGES**. After an erase or data command is sent, a timeout cannot
prove whether the ESP performed it. The summary distinguishes an acknowledged
erase, the count of ROM-acknowledged data blocks, and partial/uncertain writes.
An SD seek/read failure during transfer is reported separately from ROM replies.
A completed transfer with failed runtime verification is not called success.

If the initial flash-ID exchange fails, the installer makes one read-only retry
with a fresh ROM connection and the normal full display, matching ROM Info's
UART-register/JEDEC sequence. It records the first failed step and ROM status,
then obtains a fresh hidden-VRAM workspace before continuing. The retry is
allowed only before any erase/data command; it does not repeat a failed erase
or transfer. A successful ID still requires supported capacity, image CRC and
fit checks, and explicit **Erase and install** confirmation. This is a timing
workaround under hardware test, not proof of the Omega failure's cause.

On a failed installation, **X / ROM details** opens a second screen; **A**
returns to the installation result. Photograph both screens. Details include
the target and ROM chip-verification result, outgoing opcode and first 32-bit
argument (the register address for READ/WRITE_REG), response value, raw received
byte count, decoded frame length, reply opcode, ROM status/error and parser
fault. The first failed ID exchange and the final/retry exchange are shown
separately. Timeout, partial framing, bad SLIP escapes, oversize replies, invalid
headers, unexpected packets, ROM errors and SPI-busy failures are distinguished.
Unexpected packets share one bounded command deadline; they cannot restart it
indefinitely. Only numeric ROM metadata is retained, not serial payloads,
Wi-Fi passwords or certificates. Detail screens stay available until Continue.

Flash JEDEC ID/capacity identifies the memory, not the ESP family. A successful
ESP8266 ROM connection requires its ROM signature at `0x40001000` to equal
`0xFFF0C101`; a mismatched/unverified chip stops before flash attachment or
installation. ESP32 replacements may share a module footprint, but the ESP8266
image does not support them. ESP32-C3 uses the separate target build, security
information check and GPIO9 boot strap. Footprint alone is insufficient to
select firmware or assume the board's reset/boot/UART wiring is compatible.

The startup line **ESP ROM recovery supported** describes
a supported recovery method, not a completed probe. ROM connection and flash
identity are checked by the installer/ROM Info. A stock AT response alone proves
neither of those. Flash capacity is measured, not inferred from AT version.
# SPI RAM

The main status screen reports the capacity detected by a saved-byte address
alias check. `SPI RAM: not detected / probe failed` means the read/write/address
check did not pass; it does not distinguish an absent chip from a bus fault.
Capacities above the probe range are reported as `>=256 KiB`, rather than an
unverified exact size. UzeNet tools expect at least 128 KiB.

**Tools → Test SPI RAM** checks 32 bytes in each KiB region with 55, AA and
address patterns. Every sampled block is saved, restored and checked before
moving on or accepting Cancel. A failure reports the address and expected/read
bytes; a failed restoration is explicitly identified. This is a quick sample
test, not a full memory stress test. It sends no ESP commands and writes no
SD or EEPROM data. Interrupts remain enabled throughout.
