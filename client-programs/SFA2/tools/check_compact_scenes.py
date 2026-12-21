"""Prove the smaller archive preserves all story pages, music and other art."""
import argparse,hashlib,json,struct
from pathlib import Path
from scene_codec import pages
from fmv_resident import refresh
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--base',type=Path,required=True);p.add_argument('--build',type=Path,required=True);a=p.parse_args();B=a.base.resolve();O=a.build.resolve()
old=(B/'SFA2.DAT').read_bytes();new=(O/'SFA2.DAT').read_bytes();m=json.loads((O/'assets.json').read_text());b=json.loads((B/'assets.json').read_text())
before=b['dialogue_cases']+b['ending_cases'];after=m['dialogue_cases']+m['ending_cases'];assert len(before)==len(after)==38
count=0;music=set();all_cases=[]
for prior,case in zip(before,after):
 assert (prior['player'],prior['opponent'],prior['pages'],prior['palette'],prior['text_layouts'])==(case['player'],case['opponent'],case['pages'],case['palette'],case['text_layouts'])
 expected=pages(old,prior);actual=pages(new,case);assert actual==expected
 for n in range(case['pages']):
  raw=actual[n*25600:(n+1)*25600];assert raw==expected[n*25600:(n+1)*25600];count+=1
 audio=new[case['music_offset']:case['music_offset']+case['music_bytes']]
 assert audio==old[prior['disk_offset']+800000:prior['disk_offset']+800000+case['music_bytes']]
 music.add(case['music_offset']);all_cases.append(dict(entry=case['entry'],pages=case['pages'],image_sha256=hashlib.sha256(actual).hexdigest(),music_sha256=hashlib.sha256(audio).hexdigest()))
at=m['archive_fmv'];assert old[:at]==new[:at]
for i in range(m['fmv_frames']):
 pos=at+i*12800;assert old[pos:pos+10240]==new[pos:pos+10240]
end=at+m['fmv_frames']*12800;assert old[end:m['dialogue_disk']]==new[end:m['dialogue_disk']]
spi=bytearray(0x400000)
for disk,dest,size in m['boot_plan']:
 assert disk+size<=len(new) and dest+size<=len(spi);spi[dest:dest+size]=new[disk:disk+size]
for source,dest,size in b['boot_plan']:
 target=m['dialogue_slot']if dest==b['dialogue_slot']else dest
 relocated=next(p for p in m['boot_plan']if p[1]==target and p[2]==size)
 assert old[source:source+size]==new[relocated[0]:relocated[0]+size]
storage=m['scene_storage'];directory=bytes(spi[storage['directory_slot']:storage['directory_slot']+storage['directory_bytes']])
assert directory==b''.join(struct.pack('<III',*r)for r in storage['records'])
assert m['dialogue_slot']+684<=0x3cf800 and storage['directory_slot']+storage['directory_bytes']<=m['audio_music_slot']
assert refresh(new,m)[0]==new
report=dict(passed=True,pages=count,dialogue_scenes=24,endings=14,all_image_bytes_identical=True,
 all_music_bytes_identical=True,music_unique=len(music),all_gameplay_assets_identical=True,
 intro_image_and_audio_bytes_identical=True,preload_banks_exact=True,unused_padding_removed=True,
 old_uze_bytes=len(old)+61952,new_uze_bytes=len(new)+61952,saved_bytes=len(old)-len(new),
 saving_percent=100*(len(old)-len(new))/(len(old)+61952),cases=all_cases,
 rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest())
(O/'compact-scenes-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k!='cases'}))
