"""Stage the tested assembly build, without altering the firmware bytes."""
import hashlib,json,shutil,urllib.request
from pathlib import Path
from uze_assets import verify
root=Path(__file__).resolve().parents[1]
stage=root/'build/publish-uzenet-build3-20261028';stage.mkdir(exist_ok=True)
with urllib.request.urlopen('https://uzenet.us/api/roms',timeout=30) as response:catalog=json.load(response)
old=next(r for r in catalog['roms'] if r['room_rom_id']=='GAUNTLET')
assert old['id']==28 and old['build']==2 and old['published']
blob=(root/'default/GAUNT128.UZE').read_bytes();sha=hashlib.sha256(blob).hexdigest()
proof=json.loads((root/'build/door-neighbor-asm/summary.json').read_text())
memory=json.loads((root/'default/memory.json').read_text())
assert proof['passed'] and proof['binary_sha256']==sha and proof['memory']==memory
assets=verify(blob,root/'default');assert assets==proof['assets']
notes=('Development build 3. Further AVR assembly conversion of state copies, projectile storage, combat damage, object removal, lobber AI, pickups, chests and door searches. '
       'Flash reduced to 61,124/61,440 bytes (314 bytes saved since build 2); static SRAM remains 3,899 bytes. '
       'Targeted C-versus-assembly and real SPI/cache checks passed. Latest 120-update two-player level-9 run matched state and sampled full SPI images with zero missed, partial or black frames. '
       'Protected TAS code remains unchanged; full movie and long benchmarks were not rerun. '
       'Copy GAUNT128.UZE to the SD root and keep its filename. All nine runtime bundles, including PAUSE.DAT, are embedded. Requires BL5 5.0.6+ and 128 KiB SPI RAM. '
       'Temporary level select, 9999 health and 9 bombs remain. Local co-op and legacy UART link retained; modern UzeNet matchmaking is not included.')
assert len(notes)<=1000
manifest=dict(title='Gauntlet',version='2026-10-28 development build 3',room_rom_id='GAUNTLET',build=3,
    description=old['description'],release_notes=notes,file_name='GAUNT128.UZE',file_size=len(blob),sha256=sha,
    flash=memory['flash'],sram=memory['sram'],bundled_assets=assets['assets'],
    previous={k:old[k] for k in ('id','build','sha256')})
for name,data in [('manifest.json',manifest),('catalog-before.json',catalog),('verification.json',proof)]:
    (stage/name).write_text(json.dumps(data,indent=2)+'\n')
(stage/'GAUNT128.UZE').write_bytes(blob)
(stage/'release-notes.txt').write_text(notes+'\n')
shutil.copy2(root/'tools/publish_uzenet.py',stage/'publish_uzenet.py')
print(json.dumps(dict(stage=str(stage),sha256=sha,build=3,file_size=len(blob),flash=memory['flash'],notes_length=len(notes))))
