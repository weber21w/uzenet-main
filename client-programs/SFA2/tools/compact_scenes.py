"""Losslessly replace padded story banks with RLE graphics and shared music."""
import argparse,hashlib,json,re,shutil,struct
from pathlib import Path
from scene_codec import encode,decode
from fmv_resident import refresh
R=Path(__file__).resolve().parents[1]

def generate(out,meta):
    assert 'scene_storage' not in meta
    original=(out/'WALK.DAT').read_bytes();start=meta['dialogue_disk']
    data=bytearray(original[:start]);records=[];music={};cases=[]
    segment=meta['audio_segments'][meta['audio_tracks'][22][0]]['quads']*4
    music_bytes=segment*4
    for case in meta['dialogue_cases']+meta['ending_cases']:
        case=dict(case);old=case['disk_offset'];raw=original[old:old+case['pages']*25600]
        packed=encode(raw);assert decode(packed,len(raw))==(raw,len(packed))
        graphics=len(data);data.extend(packed)
        audio=original[old+800000:old+800000+music_bytes]
        assert len(audio)==music_bytes
        if audio not in music:music[audio]=len(data);data.extend(audio)
        records.append([graphics,music[audio],music_bytes])
        case.update(disk_offset=graphics,graphics_compressed_bytes=len(packed),
                    graphics_sha256=hashlib.sha256(raw).hexdigest(),
                    music_offset=music[audio],music_bytes=music_bytes,
                    music_sha256=hashlib.sha256(audio).hexdigest())
        cases.append(case)
    directory=len(data);data.extend(b''.join(struct.pack('<III',*r)for r in records))
    low=max(b['slot']+b['bytes']for b in meta['voice_extension']['banks']if b['slot']<meta['audio_music_slot'])
    slot=(low+3)&~3;assert slot+len(records)*12<=meta['audio_music_slot']
    plan=[list(p)for p in meta['boot_plan']];moved={}
    for p in plan:
        source,dest,size=p
        if source>=start:
            p[0]=len(data);data.extend(original[source:source+size]);moved[source]=p[0]
    plan.append([directory,slot,len(records)*12])
    directory_bytes=meta['boot_plan_delta']+len(plan)*12
    map_slot=0x3cf000+directory_bytes
    for p in plan:
        if p[1]==meta['dialogue_slot']:p[1]=map_slot
    assert map_slot+684<=0x3cf800, 'Scene map overlaps permanent spark bank'
    for b in meta['voice_extension']['banks']:
        if b['disk']in moved:b['disk']=moved[b['disk']]
    prefix=original[meta['archive_audio_directory']:meta['archive_audio_directory']+meta['boot_plan_delta']]
    audio_directory=len(data);data.extend(prefix+b''.join(struct.pack('<III',*p)for p in plan))
    meta.update(archive_bytes=len(data),archive_audio_directory=audio_directory,
                dialogue_cases=cases[:24],ending_cases=cases[24:],
                dialogue_map_disk=moved[meta['dialogue_map_disk']],dialogue_slot=map_slot,
                boot_plan=plan,boot_directory_bytes=directory_bytes,
                scene_storage=dict(codec='byte-rle-v1',directory_disk=directory,directory_slot=slot,
                    directory_bytes=len(records)*12,records=records,music_unique=len(music),
                    original_archive_bytes=len(original),original_scene_bytes=len(cases)*1048576,
                    graphics_bytes=sum(c['graphics_compressed_bytes']for c in cases),
                    music_bytes=sum(map(len,music)),all_images_and_music_identical=True))
    def defines(file,values):
        text=(out/file).read_text()
        for key,value in values.items():
            text,n=re.subn(r'(?m)^#define '+key+r' .*$',f'#define {key} {value}',text);assert n==1,key
        (out/file).write_text(text)
    defines('archive_assets.h',dict(ARCHIVE_BYTES=f'{len(data)}UL',ARCHIVE_AUDIO_DIRECTORY=f'{audio_directory}UL',
        AUDIO_DIRECTORY_BYTES=directory_bytes,BOOT_PLAN_COUNT=len(plan),BOOT_BYTES=f'{sum(p[2]for p in plan)+directory_bytes}UL'))
    defines('dialogue_assets.h',dict(DIALOGUE_SLOT=f'{map_slot}UL',MENU_RANGE_SLOT=f'{map_slot+722}UL'))
    with(out/'dialogue_assets.h').open('a')as f:
        f.write(f'#define DIALOGUE_DIRECTORY_SLOT {slot}UL\n#define DIALOGUE_AUDIO_BASE 800000UL\n#define DIALOGUE_SCENE_COUNT {len(cases)}\n')
    defines('fmv_assets.h',dict(BOOT_RESIDENT_BYTES=f'{sum(p[2]for p in plan[4:])}UL'))
    data,report=refresh(data,meta)
    (out/'WALK.DAT').unlink();(out/'WALK.DAT').write_bytes(data)
    (out/'assets.json').write_text(json.dumps(meta,indent=2)+'\n')
    (out/'fmv-resident-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    return meta

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--base',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args()
    base=a.base.resolve();out=a.out.resolve();assert base!=out;out.mkdir(exist_ok=True,parents=True)
    for source in base.iterdir():
        if source.is_file()and(source.suffix in('.h','.inc')or source.name in('assets.json','roster-assets.json')):shutil.copyfile(source,out/source.name)
    for name in('WALK.DAT','SFA2.DAT'):(out/name).unlink(missing_ok=True)
    (out/'WALK.DAT').symlink_to((base/'SFA2.DAT').resolve())
    m=generate(out,json.loads((out/'assets.json').read_text()));(out/'SFA2.DAT').symlink_to('WALK.DAT')
    print(json.dumps(dict(archive_bytes=m['archive_bytes'],saving=m['scene_storage']['original_archive_bytes']-m['archive_bytes'],scene_storage=m['scene_storage']),indent=2))
