# ESP8266 flash profiles

UNTool bundles both factory images in one padded UN_TOOL.UZE. It uses the ESP
ROM loader and JEDEC flash ID to select and CRC-check the image before erase.
This requires the SD card and working GPIO0/reset/UART wiring, but no WiFi,
account, certificate or server. Firmware installation and runtime identification
come first; WiFi and enrollment follow. Factory installation erases saved WiFi
and credentials. A cancelled/failed preflight performs no erase or write.

The supported capacities are 1, 2 and 4 MiB. A 4 Mbit chip has only 512 KiB and
is not supported. Module names alone do not establish flash capacity. GPIO1/3
are used for both ROM and AT UART, with a 9600-baud AT factory configuration.
Actual ESP-01/ESP-12F hardware still needs acceptance tests.

## Feature parity

The 1 MiB and 2/4 MiB profiles retain the same UzeNet UART-v4 game and Radio
interfaces, BL6 bootloader service, optional LAN terminal, startup diagnostics,
WiFi, networking and provisioning. The same reduced AT service profile is used
on both sizes: MQTT, mDNS, WPS and SmartConfig are omitted. They use the same mbedTLS configuration and verified-peer-chain release policy, and the same
checked NVS nothrow allocator. Base, user, WiFi, socket, ping and RF factory-test
AT commands remain included. No TLS algorithms or verification options are cut.
The LAN listener stays inactive until the user explicitly starts it.

The feature difference is ESP firmware OTA: the 1 MiB layout has one app slot
and omits both CIUPDATE and USEROTA. The SDK otherwise compiled USEROTA's HTTP
update engine even with AT_OTA_SUPPORT disabled. Its guarded removal recovers
enough space for the complete non-OTA feature set. The enabled OTA implementation
and every non-OTA user command are checked against the pinned upstream source.

Under `--coproc` builds, `build_firmware.py` also auto-enables `CONFIG_UN_VOICE`
(voice coprocessor + PA7 push-voice core, ~11.2 KiB) together with the ABI-safe
`CONFIG_UN_NO_IPV6` runtime stub (~14.8 KiB reclaimed while keeping `CONFIG_LWIP_IPV6=y`
struct layouts identical to prebuilt `libesp8266_at_core.a`) so the full 2 MiB
`--coproc --boot6 --uart0-fast` image fits inside the `0xE0000` (`917,504 B`) OTA
slot. Pass `--ipv6` (and `--no-voice` on full 2 MiB `--boot6` builds) to restore
full IPv6 runtime support; see [COPROC.md](COPROC.md) for full details.

UNTool ROM downloads/updates and ROM-loader firmware installation remain
available on every supported capacity. The 2 MiB factory image works on 2/4 MiB
chips and retains firmware OTA. Flash layouts differ; 1 MiB uses DIO/40 MHz,
while the existing 2/4 MiB profile uses DIO/80 MHz.

| Region | 1 MiB offset | Size |
| --- | --- | --- |
| Bootloader | 0x00000 | Below 0x08000 |
| Partition table | 0x08000 | 4 KiB |
| Boot selection | 0x09000 | 8 KiB |
| NVS | 0x0B000 | 20 KiB |
| Application | 0x10000 | 832 KiB |
| Customization and credentials | 0xE0000 | 128 KiB |

This is a rebuilt application with a relocated customization table, never a
truncated 2 MiB image. Certificate partition sizes and verification are retained.
Packaging checks the geometry, image size and required linked implementations,
and rejects a mixed-size bundle if any declared UzeNet feature, AT service selection or TLS option
differs. Partition size and compiler timing gates remain mandatory.

## Build

Use isolated checkouts at the pinned ESP-AT and SDK revisions, with installed
SDK submodules, Python dependencies and the recorded per-profile sdkconfig in
`profiles/`. From custom-firmware, enable the optional LAN code on both or neither:

```sh
python3 tools/build_firmware.py --checkout /path/to/1m/esp-at \
  --single-slot-1m --lan-terminal --output /path/to/1m-package
python3 tools/build_firmware.py --checkout /path/to/2m/esp-at \
  --lan-terminal --output /path/to/2m-package
```

Both defaults select the reduced AT services and enable BL6, startup tracing
and release of the verified TLS peer chain. Use `--full-at-services` on both
firmware builds and the packaging command for a full AT comparison. The make
wrapper accepts `FULL_AT_SERVICES=1` for that comparison. Explicit diagnostic comparison flags still use separate outputs and the
same hard size checks. No installed device or approved build input is modified.

From client-programs/UNTool/default, package both verified builds:

```sh
make firmware-dependency LAN_TERMINAL=1 UZENET_CHECKOUT=/path/to/2m/esp-at UZENET_1M_CHECKOUT=/path/to/1m/esp-at
make sd-release UZCA=/path/to/trusted/UZCA.BIN
```

Only UN_TOOL.UZE goes on the SD card. Firmware, helper ROMs, trust roots and all
required data use packrom dependency support. Intermediate SDK/app files are
not runtime SD files.

## Hardware acceptance

Software checks do not prove a physical boot. Test actual 1/2/4 MiB hardware:
ROM-loader installation with WiFi unavailable, runtime firmware identity,
saved WiFi across power loss, enrollment, saved mutual TLS, multiplayer across
capacities, Radio, LAN terminal, BL6 and interrupted-write recovery. Check OTA
on 2/4 MiB and its explicit absence on 1 MiB. Preserve evidence and stop on an
uncertain write or failed runtime verification.
