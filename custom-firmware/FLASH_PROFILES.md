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
ROM-loader installation and recovery remain available. It uses DIO at 40 MHz,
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
The default firmware artifacts are not replaced. The application-only output
requires the matching bootloader and partition tables; use UNTool's full recovery
package for initial installation.

From `client-programs/UNTool/default`:

```sh
make firmware-dependency UZENET_1M_CHECKOUT=/path/to/isolated/esp-at
make sd-release UZCA=/path/to/trusted/UZCA.BIN
```

UNTool selects the image from the detected flash ID. A 1 MiB module requires
the optional payload; it cannot use the default image. 512 KiB is unsupported.
Module names do not establish capacity. Confirm the flash ID and wiring.

Hardware acceptance must cover boot, saved Wi-Fi after power loss, enrollment,
TLS login, game traffic, and interrupted-write recovery on the actual 1 MiB
module. A successful build does not establish those results.
