# UzeNet Tool v1.2

Uzebox setup and diagnostics for ESP8266 UzeNet adapters. Source: `client-programs/UNTool`.
The current public hardware-test release is **v1.2, build 2026121005**, with
automatic firmware selection for 1, 2 and 4 MiB ESP8266 modules. Earlier
development version labels have been retired. Physical setup testing is pending.

The current development build is **2026121201**. It adds live connection check
ages, raw tunnel liveness checks, target-SSID display and saved-Wi-Fi reconnect,
explicit DNS/TCP/TLS/Room diagnostics, and Wi-Fi rescan/Back navigation. Host
checks pass; physical regression coverage remains listed separately below.
Updating GitHub source does not replace the public download on uzenet.us.

- [First-time setup: buttons at each step](docs/FIRST_SETUP.md)
- [Troubleshooting and Remote Help](docs/TROUBLESHOOTING.md)
- [Build, tests and release preparation](docs/DEVELOPMENT.md)
- [Historical implementation and validation notes](docs/DEVELOPMENT_NOTES.md)

Copy only **UN_TOOL.UZE** to the SD card root, keeping its filename.
Firmware, trust roots, helper programs and the LAN terminal page are embedded
using packrom's `dependency=` support. No runtime data sidecars are required.

The bundle selects a **1 MiB** or **2/4 MiB** factory image automatically from
the flash ID. The final confirmation identifies the selected profile. Only ESP
firmware OTA is disabled in the 1 MiB image. LAN terminal, BL6,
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

LAN terminal builds remain optional (`LAN_TERMINAL=0` by default).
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
