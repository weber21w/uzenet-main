"""Build MAP0 four-console trial, measure both editions, package separate SD files.
Run in WSL. Existing final release UZEs supply the unchanged BASE/assets/maps.
Development/footprint tool only: use build_network_speed.py for releases with
loading hints in BASE and every child ROM.
"""
from pathlib import Path
import argparse, hashlib, json, shutil, struct, subprocess
from avr_elf_size import avr_size
from build_uze_bundle import read_uze, ROM_BYTES
R=Path(__file__).resolve().parents[1]
D=R/'default';out=R/'build/network-test';out.mkdir(parents=True,exist_ok=True)
p=argparse.ArgumentParser();p.add_argument('--reuse-baselines',action='store_true');a=p.parse_args()
report={'hardware_tested':False,'peak_stack_measured':False,'editions':{}}
for edition,adpcm,name,prefix in [('midi',0,'MGABMBER.UZE','MBRMAP'),('ex',1,'MGABMB4X.UZE','MB4MAP')]:
    release=D/name;original=release.read_bytes();original_sha=hashlib.sha256(original).hexdigest()
    assert original[:6]==b'UZEBOX' and len(original)>=ROM_BYTES*30
    def build(test,label):
        args=['make',f'ADPCM={adpcm}','MAP=0',f'MB_NET_TEST={test}']
        with (out/f'{label}-{edition}.log').open('w') as log:
            for target in ('clean-map','single'):
                subprocess.run(args+[target],cwd=D,stdout=log,stderr=subprocess.STDOUT,check=True)
        shutil.copy2(D/'MegaBomber.elf',out/f'{label}-{edition}.elf')
    if not a.reuse_baselines:build(0,'baseline')
    base=avr_size(out/f'baseline-{edition}.elf')
    build(1,'test');trial=avr_size(out/f'test-{edition}.elf')
    mapfile=out/f'test-{edition}-map0.UZE';shutil.copy2(D/(prefix+'0.UZE'),mapfile)
    record=read_uze(mapfile)
    # The dedicated BASE is record zero; MAP0 is the first dependency record.
    # No executable/header/dependency length in BASE changes. Its CRC covers
    # only BASE code. Preserve every other byte of the validated release.
    packed=original[:ROM_BYTES]+record+original[2*ROM_BYTES:]
    assert len(packed)==len(original)
    assert packed[:ROM_BYTES]==original[:ROM_BYTES] and packed[2*ROM_BYTES:]==original[2*ROM_BYTES:]
    assert struct.unpack_from('<I',packed,0x195)[0]==len(packed)-ROM_BYTES
    folder=out/edition;folder.mkdir(exist_ok=True);(folder/name).write_bytes(packed)
    assert hashlib.sha256(release.read_bytes()).hexdigest()==original_sha
    report['editions'][edition]={
        'baseline_flash':base[0],'test_flash':trial[0],'delta_flash':trial[0]-base[0],
        'baseline_static_ram':base[1],'test_static_ram':trial[1],'delta_static_ram':trial[1]-base[1],
        'flash_free':61440-trial[0],'ram_remaining_before_stack':4096-trial[1],
        'release_source_sha256':original_sha,'trial_sha256':hashlib.sha256(packed).hexdigest(),
        'file':str(folder/name)}
(out/'footprint.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
