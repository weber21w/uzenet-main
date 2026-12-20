"""Prepare a reviewed web/module release beside production; no live writes."""
from pathlib import Path
import hashlib,json,shutil,tarfile,zipfile

release=Path('/home/ubuntu/releases/rcf1-lobby-20261024')
live=Path('/opt/uzenet/uzenet-site/try')
web=release/'web';web.mkdir(exist_ok=True)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
manifest={'previous':{}}
refresh=(release/'deployment-backup').is_dir()
if refresh:manifest=json.loads((release/'web-manifest.json').read_text())
for name in ('index.html','cuzebox.js','cuzebox.wasm','source.tar.gz','build.json','uzenet.js','library.js','audio.js'):
    if not refresh:manifest['previous'][name]=sha(live/name)
    shutil.copy2(live/name,web/name)
compiled=release/'web-source/_obj_/emscripten'
shutil.copyfile(compiled/'cuzebox.wasm',web/'cuzebox.wasm')
js=(compiled/'cuzebox.js').read_text()
assert 'cuzebox.wasm' in js
(web/'cuzebox.js').write_text(js.replace('cuzebox.wasm','cuzebox.wasm?v=rcf1-lobby-2'))
html=((release/'deployment-backup/0') if refresh else web/'index.html').read_text()
assert 'src=cuzebox.js>' in html
(web/'index.html').write_text(html.replace('src=cuzebox.js>','src="cuzebox.js?v=rcf1-lobby-2">'))
archive=(release/'deployment-backup/3') if refresh else live/'source.tar.gz'
with tarfile.open(archive,'r:gz') as old,tarfile.open(web/'source.tar.gz','w:gz') as new:
    for item in old:
        if item.name.startswith('cuzebox-ex/browser_firmware/'):continue
        if item.name in ('cuzebox-ex/browser_uart.inc','uzenet-browser/browser_uart.inc'):continue
        new.addfile(item,old.extractfile(item) if item.isfile() else None)
    new.add(release/'web-source/browser_firmware',arcname='cuzebox-ex/browser_firmware')
    for name in ('cuzebox-ex/browser_uart.inc','uzenet-browser/browser_uart.inc'):
        new.add(release/'web-source/browser_uart.inc',arcname=name)
meta=json.loads((web/'build.json').read_text())
if 'snapshot-lobby-profile8-v1' not in meta['features']:meta['features'].append('snapshot-lobby-profile8-v1')
meta['features'].append('baud-dependent-entry-tail-v1')
meta['sha256']={name:sha(web/name) for name in ('cuzebox.js','cuzebox.wasm','source.tar.gz')}
(web/'build.json').write_text(json.dumps(meta,indent=2)+'\n')
manifest['candidate']={name:sha(web/name) for name in manifest['previous']}
for path in (Path('/usr/local/bin/uzenet-room-server'),Path('/opt/uzenet/uzenet-browser/packet_gateway.py'),Path('/opt/uzenet/uzenet-browser/endpoint.so')):
    if not refresh:manifest['previous'][str(path)]=sha(path)
downloads=release/'downloads';downloads.mkdir(exist_ok=True)
fw=release/'source/uzenet-master/custom-firmware'
for profile in ('uzebox-pa7','uzebox-1m'):
    with zipfile.ZipFile(downloads/(profile+'-rcf1-lobby.zip'),'w',zipfile.ZIP_DEFLATED) as z:
        for p in (fw/'build/dist'/profile).iterdir():
            if p.is_file():z.write(p,profile+'/'+p.name)
shutil.copyfile(release.parent/'rcf1-lobby-source-20261024.tar.gz',downloads/'rcf1-lobby-source.tar.gz')
(downloads/'README.txt').write_text('RCF1 lobby build 1, 2026-10-24\n\nThe module ZIPs are application-only updates, not full factory images.\nUse the bundle matching your existing ESP-AT partition layout. Preserve saved\nsettings and credentials. See each bundle README before installing.\nThe browser already embeds this endpoint. Hardware UART remains 57600 baud.\nPhysical hardware remains untested.\n')
(downloads/'SHA256SUMS.txt').write_text(''.join(sha(p)+'  '+p.name+'\n' for p in sorted(downloads.iterdir()) if p.is_file() and p.name!='SHA256SUMS.txt'))
(release/'web-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('Prepared web/module release; production untouched.')
