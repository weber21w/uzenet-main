"""Freeze ROM-only build 12 and its completed verification evidence privately."""
from pathlib import Path
import hashlib,json,shutil
root=Path(__file__).resolve().parents[1]
stage=root/'build/release-12'
stage.mkdir(exist_ok=True)
for source,target in {
    'default/ZOMBNET.UZE':'ZOMBNET.UZE',
    'build/browser-fixture.json':'browser-fixture.json',
    'build/live-network-2/results.json':'network-2.json',
    'build/live-network-4/results.json':'network-4.json',
    'build/perf/smoothing/results.json':'profile-live32.json',
    'build/play-test/results.json':'play-test.json',
    'build/live-respawn/results.json':'respawn.json',
    'build/browser-live-room-2/results.json':'browser-2.json',
    'build/browser-live-room-4/results.json':'browser-4.json',
    'build/browser-live-room-2/visual.json':'visual-2.json',
    'build/browser-live-room-4/visual.json':'visual-4.json',
    'tools/publish_release.py':'publish_release.py',
}.items():shutil.copy2(root/source,stage/target)
digest=hashlib.sha256((stage/'ZOMBNET.UZE').read_bytes()).hexdigest()
manifest=json.loads((root/'build/release-11/manifest.json').read_text())
manifest.update(build=12,version='2026-10-25 build 12',sha256=digest,
    release_notes='Fixes nested UART servicing at VSync completion. Bounds delayed remote movement corrections to two pixels per axis per frame, gives zombie updates more of the existing packet budget, and keeps sprite assignments stable while the visible crowd fits. Gas-can snapshots share four cache lanes instead of one. Dense scanline overflow can still flicker. Persistent rooms, late join, automatic respawn and host migration remain supported. All players need build 12; no firmware or server changes are required from build 11.')
(stage/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
(stage/'measurements.json').write_text(json.dumps(dict(flash_bytes=61192,flash_headroom=248,
    static_sram_bytes=3751,physical_hardware_tested=False),indent=2)+'\n')
private=stage/'private-source';private.mkdir(exist_ok=True)
for pattern in ('*.c','*.h','Makefile','README.md','gameinfo.properties'):
    for source in root.glob(pattern):shutil.copy2(source,private/source.name)
for folder in ('tests','tools','network_kernel','data'):
    shutil.copytree(root/folder,private/folder,dirs_exist_ok=True,ignore=shutil.ignore_patterns('__pycache__'))
shutil.make_archive(str(stage),'zip',stage)
print(json.dumps(dict(stage=str(stage),sha256=digest)))
