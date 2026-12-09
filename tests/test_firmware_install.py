#!/usr/bin/env python3
from pathlib import Path
import json

ROOT = Path(__file__).resolve().parents[1]
installer = (ROOT / 'install-uzenet-core.sh').read_text()
manifest = json.loads((ROOT / 'uzenet-firmware' / 'approved.json').read_text())
contract = json.loads((ROOT / 'uzenet-api' / 'provisioning_contract.json').read_text())

assert 'install -m 0755 uzenet-firmware/uzenet-firmware.py /usr/local/sbin/uzenet-firmware' in installer
assert 'install -m 0644 uzenet-firmware/approved.json /etc/uzenet/firmware-approved.json' in installer
assert '/var/lib/uzenet/firmware /var/lib/uzenet/firmware/esp8266' in installer
assert '/usr/local/sbin/uzenet-firmware status' in installer
assert '/usr/local/sbin/uzenet-firmware sync' in installer
assert 'WARNING: approved ESP-AT firmware cache is missing' in installer
assert 'UZENET_ROM_MAX_BYTES=268435456' in installer
assert 'ROM_MAX_CURRENT < 8514048' in installer

assert manifest['version'] == contract['esp_at_version']
assert manifest['archive_name'] == contract['approved_firmware_archive']
assert manifest['factory_basename'] == contract['approved_factory_image']
assert manifest['dependency_header_bytes'] == contract['firmware_dependency_header_bytes'] == 512
assert manifest['firmware_slot_bytes'] == contract['firmware_slot_bytes'] == 4 * 1024 * 1024
assert manifest['dependency_header_bytes'] + manifest['firmware_slot_bytes'] == contract['firmware_dependency_bytes'] == 4194816
assert manifest['uze_program_region_bytes'] == contract['uze_dependency_offset'] == 61952
assert manifest['uze_total_bytes'] == contract['fixed_uze_bytes'] == 8514048

print('PASS: installer provisions pinned ESP-AT cache, self-healing sync, 256 MiB ROM ceiling, and fixed UNTool geometry')
