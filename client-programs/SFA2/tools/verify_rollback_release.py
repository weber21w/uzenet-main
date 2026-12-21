"""Verify public release bytes, then install the identical local default ROM."""
from pathlib import Path
import hashlib, json, os, urllib.request
root = Path(__file__).resolve().parents[1]
r = root/'build/rollback-release'
checks = json.loads((r/'verification.json').read_text())
def download(path):
    with urllib.request.urlopen('https://uzenet.us'+path, timeout=120) as response:
        return response.read()
blob = download('/api/roms/1/download')
assert len(blob) == checks['file_bytes']
assert hashlib.sha256(blob).hexdigest() == checks['sha256']
index = download('/try/').decode()
assert 'cuzebox-rollback4.js' in index
metadata = json.loads(download('/try/build.json'))
assert 'rollback-settle-v1' in metadata['features']
for name in ['cuzebox-rollback4.js', 'cuzebox-rollback4.wasm']:
    assert hashlib.sha256(download('/try/'+name)).hexdigest() == metadata['sha256'][name]
firmware = download('/downloads/sfa2-rollback-20261024/esp8266-rollback.zip')
assert hashlib.sha256(firmware).digest() == hashlib.sha256((r/'esp8266-rollback.zip').read_bytes()).digest()
for target in [root/'default/SFA2.uze', Path('C:/uzenet-master/client-programs/SFA2.uze')]:
    temp = target.with_suffix('.uze.new')
    temp.write_bytes(blob)
    os.replace(temp, target)
    assert hashlib.sha256(target.read_bytes()).hexdigest() == checks['sha256']
memory = json.loads((root/'build/audio-fifo/memory.json').read_text())
(root/'default/build.json').write_text(json.dumps(dict(rom_sha256=checks['sha256'], memory=memory,
    validation='Rollback build 4: native replay, two-AVR combat/quit/desync, packaged raster/title and public download checks passed. Physical hardware untested.'), indent=2)+'\n')
result = dict(passed=True, published=True, build=4, sha256=checks['sha256'],
    download='https://uzenet.us/api/roms/1/download', browser_verified=True, firmware_verified=True,
    local_default_updated=True, physical_hardware_tested=False)
(r/'published.json').write_text(json.dumps(result, indent=2)+'\n')
print(json.dumps(result, indent=2))
