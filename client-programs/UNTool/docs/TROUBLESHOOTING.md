# Troubleshooting

New to UNTool? Start with the [illustrated walkthrough](FIRST_SETUP.md). Its
[If something goes wrong](FIRST_SETUP.md#if-something-goes-wrong) section covers
the common problems. This page explains each message in more detail.

Menu paths on this page are for v1.2, where Tools is split into WiFi, Firmware,
Account / SSL, Console / HW and Status / Diag. Some on-screen hints use the
short form, such as **Tools > Install Uzenet FW**, without naming the group.

## An SSID is missing

If an SSID is missing, confirm its 2.4 GHz broadcast, the scan's AP count and
whether SPI RAM capture succeeded. Use Up/Down or Left/Right to inspect other
pages. Without SPI RAM, fallback storage is limited to the first screen of APs;
**Manual** entry remains available for a missing/hidden SSID.

## Started from UzeNet Radio

UzeNet Radio's **A** button loads UN_TOOL and leaves a return record in SPI RAM
(bank 1, 0xD1C0) naming the setup step it found missing and the file to return
to (`UN_RADIO.UZE`). UN_TOOL runs its normal start checks first:

- Radio said **certificate not set up** and UN_TOOL also finds no saved link:
  certificate setup opens directly.
- Radio said **Wi-Fi not connected** and UN_TOOL finds no Wi-Fi: Wi-Fi setup
  opens directly.
- Otherwise the start screen shows the next step as usual.

Certificate and Wi-Fi setup return to the start screen instead of the menu
while a record exists. Once the link is verified, line 8 reads **(A)[1] Back to
UzeNet Radio**. A keeps the verified tunnel open; the Radio pings it before
resetting the ESP. If `UN_RADIO.UZE` is missing from the SD root, UN_TOOL shows
the loader error and keeps the option. The record is cleared when UN_TOOL loads
the Radio. Power-on contents fail its checksum.

**ROM Info** now runs in the Startup diagnostics tool, like Config Status and
Device summary, so it starts after a short SD load.

## Main screen, Wi-Fi and SSL checks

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
After reconnection, **A / Check saved SSL** verifies the existing SSL setup.

Startup diagnostics checks a resolved DNS address, an acknowledged TCP
connection and queried TCP socket on port 34567, then an SSL socket and the
nonce-bound Room response. A failure names the last verified stage. A missing
TLS socket does not establish that a certificate expired or negotiation failed.

**X / Rescan** refreshes the AP list inside Wi-Fi setup. Back from the AP list,
password entry, or connection confirmation stays within the Wi-Fi tool.
Choosing **B / Tools** loads the Uzebox main ROM from SD through its bootloader;
that ROM-loading progress is separate from installing ESP8266 firmware.

- **Firmware update did not take:** use **Tools → Firmware → Install Uzenet FW** for
  migration from stock firmware. **Update UzeNet FW** in the same menu upgrades
  existing UzeNet firmware and keeps Wi-Fi and the certificate.
  Report the detected flash capacity and exact final installation result.
- **E09 Wi-Fi failure:** note the failed command stage, Result, Join and RX.
  Result 1 means ERROR, 2 means timeout. Join 1 means timeout, 2 password,
  3 AP not found, 4 connection failed. Check the selected SSID, WPA2 password
  and 2.4 GHz availability before repeating enrollment.
- **Saved TLS link not ready:** keep the final reason visible. Credentials can
  remain installed after a failed verification; avoid repeatedly creating guests.
  Use **A / Retry saved SSL** on the main screen first. This repeats the
  connection proof without enrolling another guest or writing credentials.
  **Y / Certificate setup** is separate. Open **Tools → Status /
  Diag → Startup diagnostics** or request Remote Help if the retry still fails.
- **AT mode unavailable:** the primary action opens diagnostics. Report the
  transport mode and recent trace, rather than assuming certificates were lost.
- **Screen cropped:** builds default to a three-character inset across the UI.
  Use **Tools → Console / HW → Display calibration**, Left/Right to preview, **A** to save
  or **B** to cancel. The saved inset survives power cycles and helper launches.
  `UI_TEXT_SHIFT=0..6` sets the build default; the usable width shrinks to fit.

The SPI RAM trace stores numeric stages/results and timestamps, firmware ID,
Wi-Fi failure details and changes between UNKNOWN, AT, TUNNEL and ROM modes.
It does not retain Wi-Fi passwords, command arguments, certificate keys or raw
UART text. Helper handoffs preserve the trace; removing power does not.
Remote Help can relay the trace during an approved support session. Its original
expiry remains in force across reconnects. **End Remote Help** clears consent.

When Wi-Fi works but saved SSL has not been verified, the start screen shows
the next step:

- **Setup 4/5: (A)[1] Set up certificate** when the ESP has no saved UzeNet
  link, even after a reset. **A** opens guest, account or SD identity setup;
  **Y / Restore saved link** opens Repair, which keeps the installed
  certificate. If this ESP was registered before, use **Y** first.
- **Setup 4/5: (A)[1] Retry saved SSL link** when a saved link exists but the
  server did not answer. **A** checks the existing credentials without creating
  a guest; **Y** opens certificate setup.

A verified connection shows **Setup 5/5 verified - SETUP COMPLETE!**

**Config Status** and **Device summary** (Tools → Status / Diag) open in the DIAG tool.
The summary's right-hand column lists each tool's measured stack use since
power-on. If a tool's stack ever overflows, it is reset before it can damage
settings and shows **STACK OVERFLOW - TOOL WAS STOPPED** when it restarts;
please report the tool name shown.

In **Tools → Status / Diag → Startup diagnostics**, press **X / Save to SD** to create a
32 KiB `UN_DIAG.TXT` report. No template or other download is needed. Existing
files are preserved: later saves use `UN_D0001.TXT`, `UN_D0002.TXT`, etc.
Failures show the SD result and stage (mount, create, write or close); a partial
report is kept and the next attempt uses a new name. Check writable FAT16/32
and free space. Export is optional and never required for setup or ordinary ROM use.
See [device and diagnostic tools](../DEVICE_TOOLS.md) for further details.

Use **Tools → Account / SSL → Repair saved SSL** when Wi-Fi and the existing certificate should work but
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
## SPI RAM

The main status screen reports the capacity detected by a saved-byte address
alias check. `SPI RAM: not detected / probe failed` means the read/write/address
check did not pass; it does not distinguish an absent chip from a bus fault.
Capacities above the probe range are reported as `>=256 KiB`, rather than an
unverified exact size. UzeNet tools expect at least 128 KiB.

**Tools → Console / HW → Test SPI RAM** checks 32 bytes in each KiB region with 55, AA and
address patterns. Every sampled block is saved, restored and checked before
moving on or accepting Cancel. A failure reports the address and expected/read
bytes; a failed restoration is explicitly identified. This is a quick sample
test, not a full memory stress test. It sends no ESP commands and writes no
SD or EEPROM data. Interrupts remain enabled throughout.

## Fixed in earlier builds

These notes describe problems that were fixed in 2026121503 to 2026121510.
They are kept for anyone still running one of those builds.

Build **2026121510** fixes another stack problem in the initial status screen,
which can occur without pressing any buttons. Full startup could retain menu,
firmware-query and saved-SSL result buffers while an AT wait called the progress
renderer. A local UART fixture reproduced a blank screen and corrupted outgoing
commands on build 1509. Startup, command-query and escape phases now release
those buffers separately; progress uses one small timer buffer. The new native
startup test also checks that every traced frame continues emitting SYNC pulses,
rather than checking only the spacing of pulses that happened to be recorded.


Build **2026121509** fixes insufficient stack margin in Wi-Fi scanning. Command
probe/configuration buffers and result formatting no longer remain live inside
the scan/parse/list call chain. The old build's scan stack guard fell to 12 bytes
with one AP and zero in a 100-AP fixture. The corrected build passed ten scans
of 33 APs with at least 234 bytes of guard remaining, a 100-AP scan, paging to
the last AP and joining. A separate trace covered HSYNC throughout scan/join.
These are emulator results; the precise cause of a particular hardware sync
loss or missing SSID still requires hardware observations/logs.

### Video loses sync while joining Wi-Fi / SSID unavailable

Build 2026121504 could exceed the AVR's available stack during the Wi-Fi join:
the main frame retained scan/setup temporaries while the join command and AT
reply parser added more buffers. A native AVR emulator reproduced a 22,742-cycle
gap between sync edges before a join command reached its loopback AP fixture.
This failure is not evidence of an incorrect password.

Build **2026121505** keeps those UI phases in separate frames and uses the
existing progress workspace for the maximum escaped join command. The Wi-Fi
main frame drops from 392 to 33 bytes and the join frame from 307 to 83 bytes.
Connection stages now have live progress. Failed station-state queries leave
the selected **Target SSID** visible and explicitly report that the ESP query
is unavailable. A real join rejection retains its stage, result and join-error
code, plus the selected network, before returning to network selection.

The scanner also no longer discards an AP solely because an extended reply
exceeds its line buffer; it parses the complete required prefix. Firmware
normally honors the requested five-field output mask, but extra fields must
not silently hide an AP. This fixes that specific parser case; it does not
establish why a particular radio scan missed an AP.

`tests/test_wifi_join_emulator.py` runs the actual AVR Wi-Fi UI against a
loopback-only AT fixture and dummy password. It covers an empty scan/rescan,
extended AP replies, AP/BSSID selection, virtual-keyboard entry, successful
SSID/IP/MAC display, and rejected-password/failed-state-query recovery. It
measures SYNC continuously across the join and requires 1820/910-cycle falling
edge intervals. The current fixed success/rejection runs recorded 18,940 and
54,170 sync falls respectively with no irregular interval. Host tests also
check the command workspace bounds and reject a missing lease before UART
configuration. No physical adapter or real access point is used by this test.

### Bootloader bar immediately after recovery ROM verification

**ESP8266 ROM verified** means the read-only recovery-ROM handshake passed; it
does not mean UzeNet firmware was installed. A fresh bootloader loading bar at
that point, before **Setup 2/5: Ready to install**, is an unexpected program
reload. Build 2026121503 still had a 512-byte validation buffer nested beneath
the recovery and installer frames; this could overflow the AVR stack before
the confirmation screen.

Build **2026121504** moves that sector buffer into the existing active progress
workspace, preserving full-sector SD reads. Missing workspace stops validation
before SD access or writes. The recovery frame drops from 693 to 174 bytes,
with a separate 15-byte validator frame. The emulator regression reproduces
the previous reload, then checks that the fixed build waits for a fresh erase
confirmation, cancels without writing, and can install the exact simulated ESP
image, verify runtime firmware, wait for Continue, and open **Setup 3/5: Connect
to WiFi**. Wi-Fi and registration remain separate guided steps.

### Tool load failed before the installer appeared

Build 2026121502 could show **Loading tool... / Check UN_TOOL.UZE on SD** when
launching **Install UzeNet firmware** from the initial screen even with an
intact SD file. A 512-byte loader sector buffer exceeded the stack space left
under the startup/menu call frames and corrupted the SD filesystem state.
The ESP installer had not started, so that failed launch did not erase or
transfer ESP firmware.

Build **2026121503** reuses the existing hidden-VRAM workspace for the sector
buffer; the loader's own stack frame drops from 548 to 52 bytes. Launch errors
also identify the failing open, seek, header read, ROM/layout or workspace
stage instead of always blaming the card. The single padded UN_TOOL.UZE still
contains all required firmware and helpers. A new native emulator regression
reproduces the old startup failure and checks both startup and Tools launch
paths without confirming an ESP erase/write.
