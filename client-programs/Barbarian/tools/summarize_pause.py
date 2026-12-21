"""Collect checks for the exact packed ROM containing the Back/Quit menu."""
from pathlib import Path
import hashlib,json,re
R=Path(__file__).resolve().parents[1]
def read(name):return json.loads((R/name).read_text(encoding='utf-8'))
sha=hashlib.sha256((R/'default/BARBARIA.uze').read_bytes()).hexdigest()
# A source edit after compiling must not masquerade as evidence for that build.
compat=hashlib.sha256(b'Barbarian SFA2 video/audio v1\0')
for folder in (R,R/'network',R/'data',R/'platform',R/'platform/sfa2',R/'platform/kernel'):
    for path in sorted(folder.rglob('*') if folder in (R/'platform/sfa2',R/'platform/kernel') else folder.iterdir(),key=lambda p:p.as_posix()):
        if path.is_file() and path.suffix.lower() in ('.c','.h','.inc','.s','.dat'):
            compat.update(path.relative_to(R).as_posix().encode()+b'\0'+path.read_bytes())
assert (R/'default/sfa/network_compat.h').read_text().strip().endswith(','.join(map(str,compat.digest()[:4]))),'Source differs from the tested build'
room=re.search(r'Room test evidence: .*?(/build/network-room/[^\s]+)',(R/'build/pause-network.log').read_text())[1][1:]
paths=dict(native='build/pause-native/results.json',gameplay='build/pause-gameplay-final/results.json',
    audio='build/pause-audio/results.json',network=room+'/results.json',assembly='build/pause-asm-check.json',
    snapshots='build/pause-snapshot-check.json',assets='build/pause-assets-check.json',
    mixer='build/audio-check/three-mixer-checks.json',art='build/frontend-art-check.json')
checks={name:read(path) for name,path in paths.items()}
for name,report in checks.items():assert report['passed'] and report['rom_sha256']==sha,(name,report.get('rom_sha256'))
assert read('build/frontend-check.json')['pause_back_quit']
assert '1536 rollback comparisons' in (R/'build/pause-host-network.log').read_text()
assert checks['network']['pause_menu']['passed'] and checks['network']['music_underruns']==[0,0]
assert checks['native']['exact_frame_restored'] and checks['native']['background_and_blood_preserved']
assert checks['audio']['gameplay_effects']['all_24'] and checks['audio']['gameplay_effects']['both_lanes']
assert checks['gameplay']['menus']['passed'] and checks['gameplay']['stack_watermark']['untouched_margin']>=128
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/pause-build.log').read_text())
layout=read('data/platform-layout.json')
sources=['platform/pause.inc','platform/pause_step.s','platform/pause_hash.s','platform/frontend.inc',
    'platform/main.c','network/barbarian_net.inc','platform/sfa2/mixer/generated/three_luts.inc',
    'tools/build_menu_font.py','tools/menu_texts.json','tools/pack_runtime_assets.py','tools/prepare_layout.py',
    'tools/prepare_sfa.py','tests/check_pause_asm.py','tests/check_pause_snapshot.py','tests/check_pause_native.py',
    'tests/check_pause_assets.py','tests/check_frontend.py','tests/check_frontend_art.py','tests/check_network_room.py',
    'tests/check_startup.py','docs/in-game-menu.md']
report=dict(passed=True,published=False,rom_sha256=sha,hardware_tested=False,
    flash_bytes=int(budget[1]),flash_free=61440-int(budget[1]),static_sram_bytes=int(budget[2]),
    spi_reserved=layout['reserved'],spi_free=layout['free'],menu_spi_bytes=checks['assets']['menu_bytes'],
    stack_watermark=checks['gameplay']['stack_watermark'],pause_assembly_cases=checks['assembly']['pause_cases'],
    crc_cases=checks['assembly']['crc_cases'],snapshot_cases=checks['snapshots']['cases'],
    mixer_cases=checks['mixer']['cases'],gameplay_fixtures=len(checks['gameplay'].get('avr_gameplay_cases',[])),
    local_menu=checks['native'],online_menu=checks['network']['pause_menu'],
    online_music_underruns=checks['network']['music_underruns'],all_24_effects_match=True,
    existing_assets_unchanged=True,evidence=paths,
    preview='build/pause-native/pause-back.png',
    source_sha256={p:hashlib.sha256((R/p).read_bytes()).hexdigest() for p in sources})
(R/'build/pause-summary.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:report[k] for k in ('passed','rom_sha256','flash_bytes','static_sram_bytes','spi_reserved',
    'spi_free','stack_watermark','gameplay_fixtures','online_music_underruns')},indent=2))
