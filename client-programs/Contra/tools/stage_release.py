"""Stage a verified single-UZE release, reproducible sources and public notes."""
import hashlib,html,json,os,shutil,subprocess,tarfile,tempfile
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/jungle';S=O/'release';P=S/'public';C=S/'source/Contra'
def read(name):return json.loads((O/name).read_text())
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def dump(path,value):path.write_text(json.dumps(value,indent=2).replace(str(R)+'/','').replace(str(R.parent)+'/','')+'\n')
def main():
    metadata=json.loads((R/'official-rom.json').read_text());number=metadata['build'];version=html.escape(metadata['version'])
    directory=f'contra-build{number}'
    build=read('bundle.json');sha=build['uze_sha256'];uze=R/'default/CONTRA.UZE'
    # Level checks boot the same file with the level program first.
    blob=uze.read_bytes();direct=(O/'direct/CONTRA.UZE').read_bytes()
    assert direct==blob[61952:2*61952]+blob[61952:];level_sha=hashlib.sha256(direct).hexdigest();build['level_first_sha256']=level_sha
    assert digest(uze)==sha and build['package_verified']
    local=read('checks.json');raster=read('network-raster-checks.json');net=read('network-game-checks.json');negative=read('network-desync-checks.json');projectiles=read('projectile-checks.json')
    for record in (net,negative):assert record['passed'] and record['uze_sha256']==sha
    for record in (local,raster,projectiles):assert record['passed'] and record['uze_sha256']==level_sha
    assert net['full_jungle_clear'] and net['matched_game_steps']>=3456
    assert all(negative['desync_detected']) and all(negative['returned_to_menu'])
    if C.exists():shutil.rmtree(C)
    P.mkdir(parents=True,exist_ok=True);C.mkdir(parents=True,exist_ok=True)
    for name in ('src','tools'):
        shutil.copytree(R/name,C/name,dirs_exist_ok=True,ignore=shutil.ignore_patterns('__pycache__','*.pyc','probe_restart.py'))
    for name in ('README.txt','LICENSE','official-rom.json'):shutil.copy2(R/name,C/name)
    (C/'default').mkdir(exist_ok=True)
    for name in ('Makefile','CONTRA.UZE'):shutil.copy2(R/'default'/name,C/'default'/name)
    generated=C/'build/jungle';generated.mkdir(parents=True,exist_ok=True)
    names=('assets.json','stages.json','assets.h','sprites.h','background.h','background_constants.inc','gameplay_data.h','pcm.h','levels.h','CONTRA.DAT','JUNGLE.DAT','LEVEL.4BPP','jungle-coop-route.json')
    for name in names:shutil.copy2(O/name,generated/name)
    (generated/'base').mkdir(exist_ok=True)
    for name in ('BASE.DAT','base_assets.h'):shutil.copy2(O/'base'/name,generated/'base'/name)
    verification=C/'verification';verification.mkdir(exist_ok=True)
    reports=('bundle.json','build.json','checks.json','network-raster-checks.json','network-game-checks.json','network-desync-checks.json','coop-core-checks.json',
        'gameplay-core-checks.json','sniper-core-checks.json','gun-core-checks.json','turret-core-checks.json','projectile-checks.json','bundle-checks.json')
    for name in reports:shutil.copy2(O/name,verification/name)
    for path in (O/'network-check/inputs.json',O/'network-inputs.json'):
        if path.exists() and len(json.loads(path.read_text())[0])>=3456:
            shutil.copy2(path,verification/'network-inputs.json');break
    # The archive includes generated build inputs, not the original ROM/TAS.
    source=P/'source.tar.gz'
    with tarfile.open(source,'w:gz') as tar:tar.add(C,arcname='Contra')
    with tempfile.TemporaryDirectory(prefix='contra-archive-repro-') as temp:
        with tarfile.open(source,'r:gz') as tar:tar.extractall(temp,filter='data')
        project=Path(temp)/'Contra'
        result=subprocess.run(['python3',str(project/'tools/build_bundle.py')],env={**os.environ,'UZEBOX_ROOT':str(R.parents[2])},capture_output=True,text=True)
        (S/'archive-reproduction.log').write_text(result.stdout+result.stderr);result.check_returncode()
        assert (project/'default/CONTRA.UZE').read_bytes()==uze.read_bytes()
    reproduction=dict(passed=True,uze_sha256=sha,original_rom_required=False,source_archive_sha256=digest(source))
    dump(P/'source-reproduction.json',reproduction)
    validation=dict(uze_sha256=sha,package_verified=True,build=build,local_avr=local,raster=raster,network=net,desync=negative,
        host_coop=read('coop-core-checks.json'),projectiles=projectiles,source_reproduction=reproduction,hardware_tested=False,
        qualification='Actual two-client AVR/ESP endpoint emulation; in-process peer transport. Physical consoles and public Internet gameplay untested.')
    dump(P/'validation.json',validation)
    shutil.copy2(uze,P/'CONTRA.UZE');shutil.copy2(R/'README.txt',P/'README.txt')
    shutil.copy2(O/'network-negative/jungle-peer-0.png',P/'gameplay.png')
    shutil.copy2(O/'network-check/jungle-peer-0.png',P/'jungle-clear.png')
    (P/'index.html').write_text(f'''<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Contra build {number}</title><link rel="stylesheet" href="/app.css"></head><body><main class="narrow wide"><section class="card pageCard"><h1>Contra</h1><p>v{version} prototype, build {number}. Requires 128 KiB SPI RAM.</p><p>Playable Jungle and Base 1 (levels 1 and 2) for one player or two local players; Jungle also for two Uzenet consoles. 128x112 nearest-sampled graphics, 60 Hz logic callbacks and a 30 fps drawing target.</p><p><a class="btn primary" href="CONTRA.UZE" download="CONTRA.UZE">Download CONTRA.UZE</a></p><p>Needs bootloader 5.0.06 or newer. Copy only CONTRA.UZE to SD and keep its filename. It contains all graphics, audio and data. Configure the custom UART-v4 ESP firmware with UNTool before network play. Both players need this build.</p><p><img src="gameplay.png" alt="Two-player Contra Jungle gameplay" style="max-width:100%;image-rendering:pixelated"></p><p>New in this build: Base 1 sound now has the NES pitch slides, fades and note lengths, with noise and drum samples at the NES balance, so shots, explosions and the death sound play as on the NES. GAME OVER at the top is drawn in a readable font, and the base picture leaves out the rock rows above and below the play area. Level 2 has no Uzenet play or score yet. Physical hardware and live Internet play are untested.</p><p>SHA-256: <code>{sha}</code></p><p><a href="README.txt">Controls and notes</a> &middot; <a href="SHA256SUMS.txt">Checksums</a> &middot; <a href="source.tar.gz">Source and verification</a> &middot; <a href="validation.json">Test results</a> &middot; <a href="jungle-clear.png">Jungle Clear</a></p></section></main></body></html>\n''')
    (P/'SHA256SUMS.txt').write_text(''.join(f'{digest(p)}  {p.name}\n' for p in sorted(P.iterdir()) if p.is_file() and p.name!='SHA256SUMS.txt'))
    manifest={**metadata,'directory':directory,'sha256':sha,'file_size':uze.stat().st_size,
        'description':'128x112 native prototype: Jungle and Base 1 for one or two local players, Jungle also for two Uzenet consoles. Requires 128 KiB SPI RAM.',
        'release_notes':'Base 1 sound effects as on the NES (pitch slides, fades, note lengths, noise and drum sample levels); readable GAME OVER; shorter base picture. Not compatible with build 4 in network play. Hardware and live Internet play untested.',
        'files':{p.name:digest(p) for p in sorted(P.iterdir()) if p.is_file()}}
    dump(S/'manifest.json',manifest)
    card=f'''  <section class="card pageCard" id="contra">
    <h2>Contra</h2>
    <p>Uzebox &middot; v{version} prototype &middot; 2026-12-17 build {number} &middot; Requires 128 KiB SPI RAM</p>
    <p>Playable Jungle and Base 1 for one player or two local players, Jungle also for two Uzenet consoles, with 128x112 nearest-sampled graphics, 60 Hz logic and a 30 fps drawing target. New: NES-accurate sound effects in level 2 and a readable GAME OVER.</p>
    <p><img src="/downloads/{directory}/gameplay.png" alt="Two-player Contra" style="max-width:100%;height:auto;image-rendering:pixelated"></p>
    <div class="downloadActions"><a class="btn primary" href="/api/roms/@ROM_ID@/download" download="CONTRA.UZE">Download CONTRA.UZE</a><a class="btn" href="/downloads/{directory}/">Release details</a></div>
    <p>Needs bootloader 5.0.06 or newer. Copy only <code>CONTRA.UZE</code> to SD and keep its filename. All graphics, audio and data are embedded. Network play requires configured custom UART-v4 Uzenet firmware and matching builds.</p>
    <p>Two emulated consoles complete Jungle with matching state. Level 2 has no Uzenet play or score yet. Physical hardware and public Internet gameplay are untested.</p>
    <p class="hint releaseHash">SHA-256: <code>{sha}</code></p>
    <div class="downloadLinks"><a class="textLink" href="/downloads/{directory}/README.txt">Controls and notes</a><a class="textLink" href="/downloads/{directory}/SHA256SUMS.txt">Checksums</a><a class="textLink" href="/downloads/{directory}/source.tar.gz">Source and verification</a><a class="textLink" href="/downloads/{directory}/validation.json">Test results</a></div>
  </section>
'''
    (S/'card.html').write_text(card);shutil.copy2(R/'tools/publish_release.py',S/'publish_release.py')
    print(json.dumps(dict(staged=str(S),sha256=sha,files=len(manifest['files']))))
if __name__=='__main__':main()
