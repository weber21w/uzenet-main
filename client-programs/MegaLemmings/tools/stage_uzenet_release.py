"""Stage the exact validated Pass 108 ROM and proof files for publication."""
from pathlib import Path
import hashlib,json,shutil
root=Path(__file__).resolve().parents[1]
proofs=root/'default/skill-strip-validation'
stage=root/'default/publication-20261030-build2';stage.mkdir(exist_ok=True)
blob=(root/'default/MEGALEMM.uze').read_bytes();sha=hashlib.sha256(blob).hexdigest()
assert sha=='4f85a6c83e2e5a296cf43642eec4d2f42a8f20c955210a08614a97a8c67b84c0'
files={'game-results':proofs/'network-results.json',
       'disconnect-results':root/'default/network-validation/skill-strip-disconnect-results.json',
       'visual-results':proofs/'visual.json','hud-results':proofs/'hud-game.json',
       'scanout-results':proofs/'scanout-results.json'}
for name,path in files.items():
    report=json.loads(path.read_text());assert report['passed'] and report['rom_sha256']==sha,name
    shutil.copy2(path,stage/(name+'.json'))
game=json.loads(files['game-results'].read_text())
assert game['matched_ticks']==347 and game['natural_finish'] and game['session_closed']
dc=json.loads(files['disconnect-results'].read_text());assert dc['disconnect_detected'] and dc['session_closed']
m=dict(title='MegaLemmings',room_rom_id='MEGALEM1',build=2,version='2026-10-30 development build 2',
       file_size=len(blob),sha256=sha,
       expected_current_sha256='6ebd2b31675254e953e95f7adb1fc070463953a9bfcad120c2d3afd5384d89d2',
       description='Lemmings-inspired Uzebox game with 591 solo levels and competitive two-player UzeNet lockstep. Requires SD card and 128 KiB SPI RAM. Save as MEGALEMM.UZE in the SD card root.',
       release_notes='Pass 108: clearer native-width HUD, steady skill selection, and temporary flashing skill descriptions directly beneath the HUD. Includes bounded visual walker prediction and assembly optimizations. Paired AVR games matched all 347 ticks through results/session closure; disconnect/recovery, 28 skill-description draws, expiry/status coexistence, SPI timing and 25,600 UART cases passed on this exact ROM. Prediction is visual only; simulation remains confirmed lockstep. Both peers need this ROM and current custom UART-v4 firmware with a provisioned Room connection. Physical Wi-Fi/public Room and real-TV readability remain untested.')
assert len(m['release_notes'])<=1000 and len(m['description'])<=240 and len(m['version'])<=32
(stage/'manifest.json').write_text(json.dumps(m,indent=2)+'\n')
(stage/'MEGALEMM.UZE').write_bytes(blob)
shutil.copy2(root/'tools/publish_uzenet.py',stage/'publish_uzenet.py')
shutil.copy2(root/'PASS108_VALIDATION.txt',stage/'PASS108_VALIDATION.txt')
print(json.dumps(dict(stage=str(stage),sha256=sha,file_size=len(blob),build=2),indent=2))
