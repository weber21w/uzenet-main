# Flash profiles

The supported module targets are ESP-01 and ESP-12F, using GPIO1/3 for UART
and GPIO0/RESET for automatic programming. Capacity is determined from the
flash chip ID, not the module name. 4 Mbit means 512 KiB; 4 MiB means 32 Mbit.
ESP-01 hardware validation is required before claiming it as verified.

The default ESP-AT build uses 2 MiB of flash and also runs on 4 MiB modules.
This development profile includes the BL6 bootloader service alongside the
existing AT and game interfaces. `--no-boot-grants` produces a separate
compatibility package without that service.
The optional 1 MiB build has one application slot and disables AT firmware OTA.
ROM-loader installation and recovery remain available. Both profiles use the
same exception-free NVS nothrow allocator; null on heap exhaustion is retained
and linked exception/new-handler users are rejected by the packager. Every
existing AT command family remains enabled. Normal assertions remain enabled. It uses DIO at 40 MHz,
retains the UART-v4 game interface and all certificate partition sizes, and
shares ROM/AT UART on GPIO1/3 in the UNTool recovery package.

| Region | 1 MiB offset | Size |
| --- | --- | --- |
| Bootloader | 0x00000 | Below 0x08000 |
| Partition table | 0x08000 | 4 KiB |
| Boot selection | 0x09000 | 8 KiB |
| NVS settings | 0x0B000 | 20 KiB |
| Application | 0x10000 | 832 KiB |
| AT customization and credentials | 0xE0000 | 128 KiB |

The application is rebuilt because the customization table address is compiled
into ESP-AT. This is not a truncated 2 MiB image. The package checks the complete
layout and rejects oversized applications. Settings and credentials are erased
by a full installation; configure Wi-Fi and enroll afterward.

## Build

Use an isolated checkout at the pinned ESP-AT revision, with the pinned SDK and
its required submodules available as `esp-idf`. Do not reuse the default checkout
for this profile. With the toolchain and Python dependencies installed:

```sh
python3 tools/build_firmware.py --checkout /path/to/isolated/esp-at --single-slot-1m
```

The build produces `build/dist/uzebox-1m` and `build/package-report-1m.json`.
BL6 is not enabled by default in this constrained profile; its existing features
are retained. `--single-slot-1m --boot-grants` is a size experiment packaged
separately as `build/dist/uzebox-1m-boot-grants`, with the same hard slot-size
check. It must fit without removing the profile's existing command families.
The LAN terminal is also omitted in 1 MiB. The default firmware artifacts are not replaced. The application-only output
requires the matching bootloader and partition tables; use UNTool's full recovery
package for initial installation.

From `client-programs/UNTool/default`:

```sh
make firmware-dependency LAN_TERMINAL=1 UZENET_CHECKOUT=/path/to/2m/esp-at UZENET_1M_CHECKOUT=/path/to/1m/esp-at
make sd-release UZCA=/path/to/trusted/UZCA.BIN
```

UNTool selects the image from the detected flash ID. A 1 MiB module requires
the optional payload; it cannot use the default image. 512 KiB is unsupported.
Module names do not establish capacity. Confirm the flash ID and wiring.

Hardware acceptance must cover boot, saved Wi-Fi after power loss, enrollment,
TLS login, game traffic, and interrupted-write recovery on the actual 1 MiB
module. A successful build does not establish those results.

## Bundled build 2026121003

The fresh 1 MiB application is 849,168 bytes in an 851,968-byte slot (2,800
bytes free). The LAN-enabled 2 MiB application is 878,608 bytes in a 917,504-byte
slot (38,896 bytes free). Both use the same allocator and AT command families;
OTA, BL6, LAN and startup tracing remain profile-dependent. Standard 2 MiB TLS
frees the verified peer chain; 1 MiB retains its existing peer-chain policy.
All certificate partition sizes and verification remain intact.

The installer selects from the flash ID, validates the selected image's CRC,
and shows its profile before the erase confirmation. A 1 MiB selection explicitly
says ESP firmware OTA is disabled. This does not disable UNTool ROM downloads.
Both complete factory images are embedded in the single padded UN_TOOL.UZE.

The per-profile sdkconfig snapshots in `profiles/` record this build. Copy the
matching snapshot into an isolated checkout before running the recipe above;
for 2 MiB also use `--lan-terminal --output /path/to/separate/package` to retain
the bundled optional LAN feature. Its listener remains off until UNTool starts it.
