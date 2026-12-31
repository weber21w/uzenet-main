# UzeNet Tool v1.2

UNTool (`UN_TOOL.UZE`) sets up the ESP8266 Wi-Fi module in a Uzebox for UzeNet.
It installs the firmware, joins Wi-Fi, registers the console and checks the link.

**[Start here: the illustrated walkthrough](docs/FIRST_SETUP.md)** shows every
step with screenshots. There is also a short version on
[uzenet.us/getstarted.html](https://uzenet.us/getstarted.html).

![The UNTool main screen after a finished setup](docs/images/untool-12-main-verified.png)

The current release is
[**v1.2, build 2026123004**](https://github.com/weber21w/uzenet-main/releases/tag/untool-2026123004),
with automatic firmware selection for 1, 2 and 4 MiB ESP8266 modules. Source:
`client-programs/UNTool`. Earlier development version labels have been retired.

## Earlier builds

Build **2026121901** bundles ESP8266 firmware built from main: room rejoin
(`RJ01`) and the join gate for online games, the deferred saved link and the
crash record (`AT+UNCRASH?`). Both flash sizes are built with
`--data-liveness --beacon-inactive-seconds 10 --deferred-link`. The deferred
link is off unless chosen: Repair's (X) power-on setting holds the saved link
until a game sends the PA7 start pulse. The tool adds Save ESP flash to SD,
Restore ESP flash from SD and Restore Espressif FW, writes ESP flash through
the esptool flasher stub at 223460 baud, and writes SD with multi-block CMD25.
Phone/PC pairing no longer crashes and offers Try again when a code expires.
**Tools > Update UzeNet FW** upgrades older UzeNet firmware and keeps Wi-Fi and
the certificate. Its number is above the 2026121804 bench build, so tools
running that build are offered the update. Most of these changes were tested
on hardware during development; this exact build has not been.

Build **2026121803** is build 2026121802 with new bundled ESP8266 firmware
that keeps streaming connections (such as UzeNet Radio) alive on routers that
beacon one network on behalf of others (Multiple BSSID). The firmware counts
data from the router as proof of life, at most every 500 ms, and allows
10 seconds without beacons before disconnecting; it also acknowledges TCP
segments that fill a receive gap at once. The 2 MiB build (application
`12889c5d...`) passed four 35 kB/s bench runs on hardware with no disconnect; the
1 MiB build uses the same settings and has not been hardware-tested.
UN_TOOL does not replace UzeNet firmware that is already installed: use
**Tools > Install Uzenet FW**, then Guided Setup to restore Wi-Fi and the
certificate (the install erases them).

Build **2026121802** is build 2026121801 without the LAN UART terminal menu
(`LAN_TERMINAL=0`), the configuration used for certificate setup on a Uzebox;
the code stays available with `LAN_TERMINAL=1`.

Build 2026121801 adds stack monitoring (painted high-water marks, a guard
that resets on overrun and reports it on the next start), fixes stack
overruns in the diagnostics, SSL import, UART console and enrollment helpers,
reports SPI RAM size up to 16 MiB, and shows Guided Setup steps with
**SETUP COMPLETE!** at the end. Started from UzeNet Radio, it opens the
Wi-Fi or certificate step the Radio found missing and offers **(A) Back to
UzeNet Radio** once setup is verified. ROM Info now runs inside the
diagnostics helper. The UzeNet Radio return trip is not yet hardware-tested.

Build **2026121510**: full startup now separates firmware/SSL
query buffers from waiting and escape paths, keeps bootloader-upgrade buffers
out of main, and renders progress with a smaller timer buffer. Scan probe/configuration/report buffers
are kept out of capture, parsing and list-drawing call chains to restore
stack margin during repeated scans. The Wi-Fi completion screen labels
the selected UzeNet server beside the certificate/SSL next step. AP selection uses A / Auto or
Y / Pin BSSID directly; finishing the password connects immediately. Enter/Y
share one Done hint. Diagnostic export creates its own
32 KiB report on FAT16/32, preserving existing reports with numbered filenames.
Incomplete setup shows its numbered step and an explicit certificate-setup
action. It also bounds the installer and
Wi-Fi call frames, reuses progress workspace for large buffers, and preserves
the selected SSID when the ESP cannot report its saved network. Wi-Fi joins
show live progress; extended scan replies retain their AP entries. It also
includes optional **SSL.CRT**
device-identity import from SD, supporting combined PEM and binary/Base64 UZP2
bundles, whitespace normalization and verified saved SSL setup. Physical
regression coverage remains listed separately below.
Updating GitHub source does not replace the public download on uzenet.us.

## Guides

- [Illustrated walkthrough: setup, updates, backups and repairs](docs/FIRST_SETUP.md)
- [Troubleshooting and Remote Help](docs/TROUBLESHOOTING.md)
- [Optional SSL.CRT import from SD](docs/SSL_SD_IMPORT.md)
- [Build, tests and release preparation](docs/DEVELOPMENT.md)
- [Historical implementation and validation notes](docs/DEVELOPMENT_NOTES.md)

## About the file

Copy only **UN_TOOL.UZE** to the SD card root, keeping its filename.
Firmware, trust roots and helper programs are embedded
using packrom's `dependency=` support. No runtime data sidecars are required.

The bundle selects a **1 MiB** or **2/4 MiB** factory image automatically from
the flash ID. The final confirmation identifies the selected profile. Only ESP
firmware OTA is disabled in the 1 MiB image. BL6 (`:6060`),
diagnostics, modern TLS and games are retained on both sizes. Both firmware
profiles omit the unused MQTT, mDNS, WPS and SmartConfig AT services. Other AT
services, including RF factory-test commands, remain available. UNTool ROM
updates remain available. Both images share the checked NVS allocator. Firmware installation uses the ESP ROM loader and the
embedded SD payload before WiFi or server access is needed.
Installation checks flash identity and validates the image before erasing.
Initial factory installation erases Wi-Fi and device credentials.

The main screen identifies the next setup action. Readiness requires a verified
saved SSL connection; an AT reply, Wi-Fi address or successful ping alone does
not prove that UzeNet Radio is ready.

To retrieve the exact last published release, with checksums verified:

```sh
python3 tools/fetch_release_inputs.py --rom
python3 tools/fetch_release_inputs.py --check --rom
```

The `--rom` option downloads the last published v1.2 ROM to
`build/release/UN_TOOL.UZE`. The pinned build inputs include both matching
firmware profiles. Use the development guide to rebuild the release from source.

SD serial-dump builds remain optional (`SERIAL_DUMP=0` by default, enabling
opt-in `:6060` LAN Debug via Bootloader 6's ESP8266 HTTP server; build with
`SERIAL_DUMP=1` to include SD serial capture instead).
The shared display inset defaults to three extra columns (`UI_TEXT_SHIFT=3`,
range 0-6). The ESP32-C3 build is separate; see
[its support notes](../../custom-firmware/ESP32-C3.md). Hardware validation of
new builds remains separate from automated software tests.

Tools now includes **Repair saved SSL**, **Display calibration**, and **Device
summary**. Repair reuses installed credentials, checks DNS/TCP first and requires
consent before changing saved transport settings. Calibration saves an inset of
0-6 columns in EEPROM across resets and embedded helpers. Summary reads the
recorded trace without disturbing a live tunnel. Installer code runs in the
embedded diagnostics helper; no additional SD files are needed.

Physical validation: [hardware regression checklist](docs/HARDWARE_REGRESSION.md).

Text entry and status dialogs use shared ASCII frames inside the saved display
inset. Password fields retain the AP name, show a masked scrolling value and
character count, and blink the insertion cursor rather than the selected key.
Frames stay in place while the field and selection cells change. Enrollment now
runs in a separate embedded helper to leave room for the UI; the SD card still
needs only UN_TOOL.UZE.

Raw serial capture is off on fresh starts. Use Select / 5 on the main screen;
see [SD Serial Dump](docs/SD_SERIAL_DUMP.md) for capture, stop and decoding steps.
