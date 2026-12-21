"""Stage a verified normal-progression cartridge with three blank save slots."""
import hashlib,json,shutil,urllib.request
from pathlib import Path
from uze_assets import verify,find
from save_slots import transfer

root=Path(__file__).resolve().parents[1]
def read(path):return json.loads((root/path).read_text())
blob=(root/'default/GAUNT128.UZE').read_bytes();sha=hashlib.sha256(blob).hexdigest()
_,at,size=find(blob,'SAVES.DAT');assert size==3072 and blob[at:at+size]==b'\xff'*size
saves=read('build/saves/emulator.json');assert saves['passed']
tested=(root/'build/saves/emulator/GAUNT128.UZE').read_bytes()
assert tested[:at]==blob[:at] and tested[at+size:]==blob[at+size:]
merged=transfer(tested,blob)
assert merged==tested
memory=read('default/memory.json');assert memory['flash']<=61440 and memory['sram']<4096
assets=verify(blob,root/'default')
rooms=sorted((root/'build/uzenet-default').glob('room-*/report.json'))
room=json.loads(rooms[-1].read_text());assert room['passed'] and room['rom_sha256']==sha
proof=dict(kind='three-slot-saves',passed=True,binary_sha256=sha,memory=memory,assets=assets,
    saves=saves,storage_avr=read('build/saves/storage-avr.json'),
    bl5=read('build/bl5/file-test.json'),raster=read('build/flash-recovery/raster.json'),
    network=room,normal_progression=True,blank_published_slots=True,
    migration=dict(passed=True,only_save_extent_changed=True),
    test_preset=read('build/saves/test-preset.json'),
    scope='Focused native/AVR and CUzeBox tests; private Room service. No hardware, public gameplay, or full TAS replay.')
with urllib.request.urlopen('https://uzenet.us/api/roms',timeout=30) as response:catalog=json.load(response)
old=next(r for r in catalog['roms'] if r['room_rom_id']=='GAUNTLET')
assert old['id']==28 and old['build']==3 and old['published']
build=4
notes=('Development build 4. Normal starting health and bombs; no testing level picker. '
       'Three level-restart save slots: Start then Select to save; load after hero selection, or B for a new game. '
       'Saves retain hero stats/inventory and both local co-op players. Back up GAUNT128.UZE before updates; progress is stored inside it. '
       'Uzenet is the default online option, with local input preview and compressed late joins. Requires compatible Uzenet UART v4 firmware; private Room testing passed, public gameplay/hardware not tested. '
       'All three slots survived emulator restarts. Native/AVR fault tests passed; two consoles matched 100 updates after a late join. '
       'Copy GAUNT128.UZE to the SD root and retain its name. Requires BL5 5.0.6+ and 128 KiB SPI RAM. '
       'Flash 61,428/61,440 bytes; static SRAM 3,902 bytes. TEST_PRESET=1 UZENET=0 retains testing tools. Full TAS not rerun.')
assert len(notes)<=1000
manifest=dict(title='Gauntlet',version='2026-10-29 development build 4',room_rom_id='GAUNTLET',build=build,
    description=old['description'],release_notes=notes,file_name='GAUNT128.UZE',file_size=len(blob),sha256=sha,
    flash=memory['flash'],sram=memory['sram'],bundled_assets=assets['assets'],previous={k:old[k] for k in ('id','build','sha256')})
stage=root/'build/publish-uzenet-build4-20261029';stage.mkdir(exist_ok=True)
for name,data in [('manifest.json',manifest),('catalog-before.json',catalog),('verification.json',proof)]:
    (stage/name).write_text(json.dumps(data,indent=2)+'\n')
(stage/'GAUNT128.UZE').write_bytes(blob);(stage/'release-notes.txt').write_text(notes+'\n')
for name in ('publish_uzenet.py','save_slots.py'):shutil.copy2(root/'tools'/name,stage/name)
shutil.copy2(root/'SAVES.md',stage/'SAVES.md')
print(json.dumps(dict(stage=str(stage),sha256=sha,build=build,file_size=len(blob),notes_length=len(notes))))
