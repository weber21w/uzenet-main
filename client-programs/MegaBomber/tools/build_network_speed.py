"""Rebuild every ROM so flash destinations always restore emulator pacing.
Retain the existing release's complete asset tail and bundle metadata.
"""
from pathlib import Path
import hashlib,json,shutil,struct,subprocess,zlib
from concurrent.futures import ThreadPoolExecutor
from build_uze_bundle import read_uze,ROM_BYTES
from avr_elf_size import avr_size
R=Path(__file__).resolve().parents[1];D=R/'default';out=R/'build/network-speed'
out.mkdir(parents=True,exist_ok=True)
report={'hardware_tested':False,'peak_stack_measured':False,'editions':{}}
fast=bytes.fromhex('04c0554358450100feff');normal=bytes.fromhex('04c0554358450000ffff')
for edition,adpcm,name,prefix,intro in [('midi',0,'MGABMBER.UZE','MBRMAP','MBINTRO.UZE'),('ex',1,'MGABMB4X.UZE','MB4MAP','MB4INTRO.UZE')]:
    original=(D/name).read_bytes(); records=[]; sizes=[]
    folder=out/edition;folder.mkdir(exist_ok=True)
    with (folder/'intro.log').open('w') as log:
        for target in ('clean','all'):
            subprocess.run(['make','-f','Makefile.intro',f'ADPCM={adpcm}',target],cwd=D,stdout=log,stderr=subprocess.STDOUT,check=True)
    base=bytearray(read_uze(D/intro));header=bytearray(original[:512])
    header[8:12]=base[8:12];header[0x14e:0x152]=base[0x14e:0x152]
    base[:512]=header;records.append(bytes(base))
    shutil.copy2(D/'MegaBomberIntro.elf',folder/'intro.elf')
    def build_map(m):
        # Each map owns its objects/dependency files; sources remain shared.
        work=R/('.speed-build-'+edition+'-'+str(m));work.mkdir(exist_ok=True)
        with (folder/f'map{m}.log').open('w') as log:
            args=['make','-f',str(D/'Makefile'),f'ADPCM={adpcm}',f'MAP={m}',f'MB_NET_TEST={int(m==0)}']
            for target in ('clean-map','single'):
                subprocess.run(args+[target],cwd=work,stdout=log,stderr=subprocess.STDOUT,check=True)
        record=read_uze(work/(prefix+str(m)+'.UZE'))
        flash,ram=avr_size(work/'MegaBomber.elf')
        shutil.copy2(work/'MegaBomber.elf',folder/f'map{m}.elf')
        print(edition,m,flash,ram,flush=True)
        return record,{'map':m,'flash':flash,'static_ram':ram}
    with ThreadPoolExecutor(max_workers=4) as pool:
        for record,size in pool.map(build_map,range(29)):
            records.append(record);sizes.append(size)
    identity=b'MB4MIDI0' if not adpcm else b'MB4ADPC0'
    assert identity+bytes([3,0,0,0]) in records[1]
    for i,rec in enumerate(records):
        size=struct.unpack_from('<I',rec,8)[0];program=rec[512:512+size]
        assert size<=61440 and fast in program and normal in program,(edition,i)
        assert zlib.crc32(program)==struct.unpack_from('<I',rec,0x14e)[0]
        assert rec[512+size:]==b'\xff'*(ROM_BYTES-512-size)
    packed=b''.join(records)+original[30*ROM_BYTES:]
    assert len(packed)==len(original)
    assert packed[30*ROM_BYTES:]==original[30*ROM_BYTES:]
    assert struct.unpack_from('<I',packed,0x195)[0]==len(packed)-ROM_BYTES
    assert (D/name).read_bytes()==original
    (folder/name).write_bytes(packed)
    report['editions'][edition]={'trial_sha256':hashlib.sha256(packed).hexdigest(),
        'file':str(folder/name),'test_flash':sizes[0]['flash'],'test_static_ram':sizes[0]['static_ram'],
        'flash_free':61440-sizes[0]['flash'],'ram_remaining_before_stack':4096-sizes[0]['static_ram'],
        'all_maps':sizes,'marker_verified_records':len(records)}
(out/'footprint.json').write_text(json.dumps(report,indent=2)+'\n')
