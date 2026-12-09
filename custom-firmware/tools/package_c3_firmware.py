"""Package the C3 build for UNTool; omit credentials and saved configuration."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
from esptool.bin_image import LoadFirmwareImage

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--checkout', type=Path, default=ROOT / 'upstream/esp-at-c3')
parser.add_argument('--untool', type=Path, default=ROOT.parent / 'client-programs/UNTool')
args = parser.parse_args()
tree = args.checkout.resolve()
built = tree / 'build'
lock = json.loads((ROOT / 'upstream.c3.lock.json').read_text())
for repo, key in ((tree, 'commit'), (tree / 'esp-idf', 'sdk_commit')):
    if subprocess.check_output(['git', '-C', str(repo), 'rev-parse', 'HEAD'], text=True).strip() != lock[key]:
        raise SystemExit('Unexpected source revision')
config = dict(line.split('=', 1) for line in (tree / 'sdkconfig').read_text().splitlines()
              if line.startswith('CONFIG_') and '=' in line)
if config.get('CONFIG_UN_FAULT_INJECTION') == 'y':
    raise SystemExit('Test fault-injection firmware cannot be packaged for production')
for key in ('IDF_TARGET_ESP32C3', 'UN_ENABLE', 'UN_RELAY', 'AT_BASE_ON_UART', 'ESP_CONSOLE_NONE',
            'AT_SSL_CLIENT_SERVER_AUTH_CLIENT', 'AT_SSL_CLIENT_CLIENT_AUTH_SERVER'):
    if config.get('CONFIG_' + key) != 'y':
        raise SystemExit('Required configuration disabled: ' + key)
if config.get('CONFIG_AT_UART_DEFAULT_FLOW_CONTROL') != '0':
    raise SystemExit('Uzebox UART requires flow control disabled')
flash = json.loads((built / 'flasher_args.json').read_text())
for folder in ('src', 'include'):
    for source in (ROOT / folder).glob('*'):
        if source.is_file() and source.name not in ('un_round.h','un_round.c') and (tree / 'main/un' / source.name).read_bytes() != source.read_bytes():
            raise SystemExit('Rebuild changed source: ' + source.name)
for name in ('un_esp.inc', 'un_net.inc'):
    if (ROOT / 'firmware' / name).read_bytes() != (tree / 'main/interface/uart' / name).read_bytes():
        raise SystemExit('Rebuild changed adapter: ' + name)
if flash['flash_settings'] != dict(flash_mode='dio', flash_size='4MB', flash_freq='40m'):
    raise SystemExit('Unexpected C3 flash geometry')
image = bytearray(b'\xff' * 0x230000)
segments = []
for name, expected in (('bootloader', 0), ('partition-table', 0x8000),
                       ('otadata', 0xd000), ('at_customize.csv', 0x1e000),
                       ('factory_param', 0x1f000), ('app', 0x60000)):
    entry = flash[name]
    offset = int(entry['offset'], 0)
    path = (built / entry['file']).resolve()
    if offset != expected or not path.is_relative_to(built.resolve()):
        raise SystemExit('Unexpected flash segment: ' + name)
    data = path.read_bytes()
    end = offset + len(data)
    if not data or end > len(image) or any(offset < p['end'] and end > p['offset'] for p in segments):
        raise SystemExit('Overlapping or oversized segment: ' + name)
    if name in ('bootloader', 'app'):
        if data[0] != 0xe9 or struct.unpack_from('<H', data, 12)[0] != 5:
            raise SystemExit('Image is not ESP32-C3: ' + name)
        parsed = LoadFirmwareImage('esp32c3', str(path))
        parsed.verify()
        if parsed.checksum != parsed.calculate_checksum() or (
                parsed.append_digest and parsed.stored_digest != parsed.calc_digest):
            raise SystemExit('Image checksum or digest mismatch: ' + name)
    if name == 'app' and b'+UZFW:4,2\r\n' not in data:
        raise SystemExit('C3 firmware identity is missing')
    image[offset:end] = data
    segments.append(dict(name=name, offset=offset, end=end,
                         sha256=hashlib.sha256(data).hexdigest()))
if any(b != 0xff for b in image[0x20000:0x38000]) or any(b != 0xff for b in image[0x10000:0x1e000]):
    raise SystemExit('Credential or NVS regions are not blank')
sys.path.insert(0, str(args.untool / 'tools'))
from build_firmware_dependency import build, validate
dependency = bytearray(build(bytes(image), 'UN4-C3-4.1.1', 'ESP-C3F UART21/20'))
dependency[104:112] = b'UZNETC34'
validate(dependency)
out = args.untool / 'build/firmware-c3'
out.mkdir(parents=True, exist_ok=True)
(out / 'UZENET4.BIN').write_bytes(image)
(out / 'UZENET4.DEP').write_bytes(dependency)
(out / 'manifest.json').write_text(json.dumps(dict(target='esp32c3', segments=segments,
    hardware_tested=False, image_sha256=hashlib.sha256(image).hexdigest()), indent=2) + '\n')
print('C3 dependency:', out)
