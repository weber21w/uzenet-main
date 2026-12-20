#!/usr/bin/env python3
"""Package a verified custom Uzenet build for full UNTool recovery.

All flash is initialized to FF. No development certificates, keys or NVS are
included. This factory recovery image deliberately replaces saved settings.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
from build_firmware_dependency import build, validate

MARKER = b"UZNETFW4"
KEEP = {"bootloader", "partition_table", "otadata", "app", "at_customize", "factory_param"}
PARITY_FIELDS=('command_families','uart_protocol_version','lan_terminal_enabled',
    'bootloader_service_enabled','relay_enabled','small_nothrow_allocator',
    'startup_trace','network_low_latency','configured_beacon_inactive_seconds',
    'tls_configuration','source_sha256','runtime_trace','game_client_on_demand',
    'uart_direct_comparison','custom_mode_entry_enabled','reduced_at_services',
    'omitted_at_services','deferred_saved_link')


def validate_profile_parity(primary, small):
    """Bundled sizes have the same feature contract, with only OTA omitted."""
    if not primary['firmware_ota_enabled'] or small['firmware_ota_enabled']:
        raise ValueError('Expected OTA on 2/4 MiB and disabled on 1 MiB')
    for field in PARITY_FIELDS:
        if primary[field]!=small[field]:
            raise ValueError('Firmware profiles differ beyond OTA: '+field)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def compose(root, checkout=None, report_name="package-report.json"):
    root = Path(root).resolve()
    tree = Path(checkout).resolve() if checkout else root / "upstream/esp-at"
    built = tree / "build"
    report = json.loads((root / "build" / report_name).read_text())
    if report["status"] != "passed" or report["uart_protocol_version"] != 4:
        raise ValueError("A verified UART-v4 firmware build is required")
    flash = json.loads((built / "flasher_args.json").read_text())
    small = flash['flash_settings']['flash_size'] == '1MB'
    expected = {"flash_mode": "dio", "flash_size": "1MB" if small else "2MB", "flash_freq": "40m" if small else "80m"}
    if flash["flash_settings"] != expected or report['flash_settings'] != expected:
        raise ValueError("Review the changed ESP flash geometry before packaging")
    if small:
        config=(tree/'sdkconfig').read_text()
        if 'CONFIG_AT_OTA_SUPPORT=y' in config or 'CONFIG_AT_CUSTOMIZED_PARTITION_TABLE_OFFSET=0xE0000' not in config:
            raise ValueError('1 MiB requires relocated customization and disabled OTA')
        geometry=[(p['name'],p['offset'],p['size']) for p in report['partitions']]
        if geometry != [('otadata',0x9000,0x2000),('nvs',0xB000,0x5000),('ota_0',0x10000,0xD0000),('at_customize',0xE0000,0x20000)]:
            raise ValueError('Unexpected 1 MiB partitions')
    image = bytearray(b"\xff" * ((1 if small else 2) * 1024 * 1024))
    segments = []
    for name in sorted(KEEP):
        entry = flash[name]
        offset = int(entry["offset"], 0)
        path = (built / entry["file"]).resolve()
        if not path.is_relative_to(built.resolve()):
            raise ValueError("Flash segment escapes build directory")
        data = path.read_bytes()
        end = offset + len(data)
        if not data or offset < 0 or end > len(image):
            raise ValueError("Flash segment exceeds image: " + name)
        if any(offset < s["offset"] + s["bytes"] and end > s["offset"] for s in segments):
            raise ValueError("Overlapping flash segment: " + name)
        if name == "app" and (sha(data) != report["app_sha256"] or offset != 0x10000):
            raise ValueError("Application differs from verified package")
        if name == "partition_table" and sha(data) != report["partition_table_sha256"]:
            raise ValueError("Partition table differs from verified package")
        if name == "factory_param":
            # ESP-12F Uzebox wiring shares ROM and AT UART pins. The inherited
            # WROOM-02 profile swaps to GPIO15/13 and would disappear after boot.
            if len(data) < 88 or data[:3] != b"\xfc\xfc\x03":
                raise ValueError("Review changed factory parameter format")
            data = bytearray(data)
            struct.pack_into("<I", data, 12, 9600)
            data[16:22] = bytes([1, 3, 255, 255, 255, 255])
            data = bytes(data)
        image[offset:end] = data
        segments.append(dict(name=name, offset=offset, bytes=len(data), sha256=sha(data)))
    # Never install the SDK's sample PKI, even if present in flash_project_args.
    for name, entry in flash.items():
        if name.endswith(("_cert", "_key", "_ca")):
            offset = int(entry["offset"], 0)
            if any(b != 0xff for b in image[offset:offset + 0x2000]):
                raise ValueError("PKI range is not blank: " + name)
    dependency = bytearray(build(bytes(image), "UN4-2.3.0.0", "ESP-12F UART1/3"))
    dependency[104:112] = MARKER
    dependency[112:144] = bytes.fromhex(report["app_sha256"])
    validate(dependency)
    return bytes(image), bytes(dependency), dict(
        firmware="Uzenet UART v4", base_esp_at="2.3.0.0",
        image_bytes=len(image), image_sha256=sha(image),
        dependency_sha256=sha(dependency), application_sha256=report["app_sha256"],
        application_bytes=report['app_bytes'], application_slot_bytes=report['app_slot_bytes'],
        firmware_ota_enabled=report['firmware_ota_enabled'],
        lan_terminal_enabled=report['lan_terminal_enabled'],
        bootloader_service_enabled=report['bootloader_service_enabled'],
        small_nothrow_allocator=report['small_nothrow_allocator'],
        reduced_at_services=report['reduced_at_services'],
        omitted_at_services=report['omitted_at_services'],
        deferred_saved_link=report['deferred_saved_link'],
        segments=segments, credentials="blank", nvs="blank",
        hardware_tested=False, flashed=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--firmware-root", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--checkout", type=Path, help="Isolated primary 2 MiB checkout")
    parser.add_argument("--lan-terminal", action="store_true", help="Primary image includes the LAN terminal")
    parser.add_argument("--full-at-services", action="store_true", help="Both builds retain the full general-purpose AT comparison profile")
    parser.add_argument("--one-m-checkout", type=Path, help="Include a verified single-slot 1 MiB build")
    parser.add_argument("--beacon-inactive-seconds", type=int, choices=range(3, 61), default=6,
                        help="Beacon timeout both builds were configured with")
    args = parser.parse_args()
    root = args.firmware_root.resolve()
    args.output=args.output.resolve()
    args.output.mkdir(parents=True, exist_ok=True)
    primary=args.checkout.resolve() if args.checkout else root/'upstream/esp-at'
    primary_report=args.output/'primary-report.json'
    env = dict(os.environ, PYTHONPATH=str(root / "build/python-deps") +
               os.pathsep + os.environ.get("PYTHONPATH", ""))
    # Verify pinned SDK, installed sources, linked symbols, image checksum and
    # slot sizes immediately before constructing a factory image.
    subprocess.run([sys.executable, str(root / "tools/package_firmware.py"),
                   '--checkout',str(primary),'--output',str(args.output/'primary-app'),
                   '--report',str(primary_report),*(['--lan-terminal'] if args.lan_terminal else []),
                   *(['--full-at-services'] if args.full_at_services else []),
                   '--beacon-inactive-seconds',str(args.beacon_inactive_seconds)],
                   cwd=root, env=env, check=True)
    image, dependency, manifest = compose(root,primary,str(primary_report))
    if len(image)!=2*1024*1024:
        raise ValueError('Primary firmware must use the 2 MiB layout')
    if args.one_m_checkout:
        subprocess.run([sys.executable,str(root/'tools/package_firmware.py'),
            '--checkout',str(args.one_m_checkout.resolve()),'--output',str(args.output/'one-m-app'),
            '--report',str(args.output/'one-m-report.json'),
            *(['--lan-terminal'] if args.lan_terminal else []),
            *(['--full-at-services'] if args.full_at_services else []),
                   '--beacon-inactive-seconds',str(args.beacon_inactive_seconds)],cwd=root,env=env,check=True)
        small, _, small_manifest=compose(root,args.one_m_checkout,str(args.output/'one-m-report.json'))
        validate_profile_parity(json.loads(primary_report.read_text()),
            json.loads((args.output/'one-m-report.json').read_text()))
        from build_firmware_dependency import add_one_m
        dependency=add_one_m(dependency,small)
        manifest['one_m']=small_manifest
        manifest['dependency_sha256']=sha(dependency)
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "UZENET4.BIN").write_bytes(image)
    (args.output / "UZENET4.DEP").write_bytes(dependency)
    (args.output / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print("Verified Uzenet factory image and dependency:", args.output)


if __name__ == "__main__":
    main()
