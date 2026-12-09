# ESP32-C3 target

The ESP8266 and ESP32-C3 use separate firmware and UNTool builds. The shared
UzeNet UART v4 game protocol remains the same. C3 hardware validation is pending;
do not publish this target as a tested release until flashing, enrollment and a
game session have passed on an ESP-C3F.

## Wiring

| Uzebox | ESP-C3F |
| --- | --- |
| PA7 | GPIO9 / BOOT |
| PD3 | EN |
| UART TX | GPIO20 / RX |
| UART RX | GPIO21 / TX |
| Ground | Ground |

Use the module's required 3.3 V supply and boot-strapping resistors. GPIO8 must
remain high for UART download mode. PA7 and PD3 assert low and release; they must
not drive a 5 V high into the module. The factory profile uses UART0 for both
ROM flashing and AT commands, starts AT at 9600 baud, and disables UART console
logging. ROM flashing remains at 115200 baud.

## Firmware build

`upstream.c3.lock.json` pins ESP-AT and ESP-IDF separately from the ESP8266 build.
Clone ESP-AT into `upstream/esp-at-c3`, check out the pinned revision, clone
ESP-IDF into its `esp-idf` directory and check out the pinned SDK revision.
Initialize the SDK submodules recursively. On WSL, clone with Linux Git and LF
line endings. Run the SDK's `install.sh esp32c3`, then source `export.sh`.

From the activated environment:

```sh
python tools/build_c3_firmware.py
python tools/package_c3_firmware.py
```

Both commands accept `--checkout /path/to/esp-at-c3`. A checkout inside WSL's
Linux filesystem builds much faster than one under `/mnt/c`. The packaged
factory image is `client-programs/UNTool/build/firmware-c3/UZENET4.BIN`.

The factory image includes blank NVS and credential storage. It uses named
certificate partitions so UNTool can retain the existing enrollment flow.
Packaging does not flash hardware or replace the ESP8266 dependency.

## UNTool build

Build `client-programs/UNTool/default` for ESP8266, or
`client-programs/UNTool/default-c3` for ESP32-C3. Each output directory contains
its own complete `UN_TOOL.UZE`; copy only the appropriate version to the card.
The C3 build requires a 4 MiB module. Its dependency marker is `UZNETC34`, its
firmware identity is `+UZFW:4,2`, and its server update ID is `UNTOOLC3`.
The ESP8266 identities remain unchanged. The C3 updater requires a separately
published server catalog entry; it must never select the ESP8266 entry.

The ROM loader verifies the selected chip family before proceeding. C3 uses
GET_SECURITY_INFO, four-byte reply status, SPI_ATTACH, the C3 SPI register map,
and the extended FLASH_BEGIN request. The ESP8266 retains its erase workaround.

## Validation

Both firmware targets and both AVR installers build. The ROM protocol tests
cover both families, wrong-chip rejection and C3 secure-boot rejection. Shared
protocol tests, factory-data tests and production validation of the complete
C3 bundle pass. Each AVR installer uses 61,316 of 61,440 program bytes.

Still check on C3 hardware: ROM detection,
firmware upload and reboot, WiFi scan and persistence, certificate enrollment,
saved server connection, PA7 mode entry/exit and a multiplayer session. Confirm
wrong-target installers fail before any erase. CUzeboxEX's ESP8266 simulation
does not establish C3 ROM-loader compatibility.
