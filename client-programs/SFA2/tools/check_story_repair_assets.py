"""Compare retained pixels, sound/music bytes and source victory evidence."""
import argparse,hashlib,json,struct
from pathlib import Path
import numpy as np
from PIL import Image
from scene_codec import pages
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--base',type=Path,required=True);p.add_argument('--build',type=Path,required=True);a=p.parse_args()
B,O=a.base.resolve(),a.build.resolve();old=json.loads((B/'assets.json').read_text());new=json.loads((O/'assets.json').read_text())
before,after=(B/'SFA2.DAT').read_bytes(),(O/'SFA2.DAT').read_bytes()
assert old['palettes']==new['palettes']
def resident(meta,data):
 ram=bytearray(0x400000)
 for src,dest,n in meta['boot_plan']:ram[dest:dest+n]=data[src:src+n]
 return ram
previous,current=resident(old,before),resident(new,after)
lookup={(r['fighter'],r['pose'],r['flipped']):r for r in new['pose_library']};poses=0
for a in old['pose_library']:
 b=lookup[a['fighter'],a['pose'],a['flipped']];assert(a['width'],a['height'])==(b['width'],b['height'])
 x=old['archive_fighters'][a['fighter']][0]+a['offset']-old['sprite_offset']
 y=new['archive_fighters'][b['fighter']][0]+b['offset']-new['sprite_offset']
 assert before[x:x+a['bytes']]==after[y:y+b['bytes']],('old pose',a['fighter'],a['pose'],a['flipped'])
 poses+=1
for a,b in zip(old['audio_sfx_clips'],new['audio_sfx_clips']):
 assert a['source_sha256']==b['source_sha256']and a['bytes']==b['bytes']and a['id']==b['id']
 assert previous[a['offset']:a['offset']+a['bytes']]==current[b['offset']:b['offset']+b['bytes']]
for a,b in zip(old['archive_stages'],new['archive_stages']):assert before[a:a+51200]==after[b:b+51200]
for(a,n),(b,k)in zip(old['archive_music'],new['archive_music']):assert n==k and before[a:a+n]==after[b:b+k]
assert old['selection_bytes']==new['selection_bytes']
assert before[old['selection_offset']:old['selection_offset']+old['selection_bytes']]==after[new['selection_offset']:new['selection_offset']+new['selection_bytes']]
assert old['menu_idle_ranges']==new['menu_idle_ranges']and old['menu_idle_bytes']==new['menu_idle_bytes']
a=bytearray(before[old['archive_menu_idle']:old['archive_menu_idle']+old['menu_idle_bytes']]);b=bytearray(after[new['archive_menu_idle']:new['archive_menu_idle']+new['menu_idle_bytes']])
# Descriptor global pose IDs change as new poses are inserted. All source idle
# pixels, dimensions, anchors, timings and row bounds must remain byte-exact.
for offset in range(0,old['menu_idle_bounds']-old['menu_idle_slot'],14):
 a[offset+8:offset+10]=b[offset+8:offset+10]
assert a==b
for a,b in zip(old['archive_versus'],new['archive_versus']):assert before[a:a+25600]==after[b:b+25600]
for a,b in zip(old['dialogue_cases']+old['ending_cases'],new['dialogue_cases']+new['ending_cases']):
 assert(a['player'],a['opponent'],a['pages'])==(b['player'],b['opponent'],b['pages'])
 assert pages(before,a)==pages(after,b)
 assert a['music_bytes']==b['music_bytes']and before[a['music_offset']:a['music_offset']+a['music_bytes']]==after[b['music_offset']:b['music_offset']+b['music_bytes']]
for frame in range(old['fmv_frames']):
 x=old['archive_fmv']+frame*12800;y=new['archive_fmv']+frame*12800
 assert before[x:x+10240]==after[y:y+10240]
# Check the renderer's implicit facing offset against pixels for every source
# pose, including transparent frames and pairs shared by deduplication.
bounds_checked=0
for r in new['pose_library']:
 w,h=r['width'],r['height'];descriptor=new['frame_table_offset']+(64+new['pose_library'].index(r)//2)*14
 first=int.from_bytes(after[descriptor+12:descriptor+14],'little')
 start=new['row_bounds_offset']+(first+int(r['flipped'])*((h+7)//8))*16
 source=new['archive_fighters'][r['fighter']][0]+r['offset']-new['sprite_offset']
 raw=np.frombuffer(after[source:source+r['bytes']],np.uint8)
 pixels=np.stack((raw>>4,raw&15),axis=1).reshape(h,w)
 expected=bytearray(h*2)
 for y,row in enumerate(pixels):
  pairs=np.flatnonzero((row[::2]!=0)|(row[1::2]!=0))
  if len(pairs):expected[y*2:y*2+2]=bytes((int(pairs[0]*2),int((pairs[-1]+1)*2)))
 assert after[start:start+h*2]==expected,('row bounds facing pair',r['fighter'],r['pose'],r['flipped'])
 bounds_checked+=1
proof=json.loads((R/'assets/resources/combat/victory-variants.json').read_text());rom=(R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes();components=0
assert hashlib.sha256(rom).hexdigest()==proof['source_rom_sha256']
for c in proof['clips']:
 assert hashlib.sha256((R/c['source']).read_bytes()).hexdigest()==c['source_sha256']
 for part in c['components']:
  brr=rom[part['rom_offset']:part['rom_offset']+part['brr_bytes']]
  assert hashlib.sha256(brr).hexdigest()==part['brr_sha256']and brr[-9]&1;components+=1
roster=json.loads((R/'assets/fighters.json').read_text());colors=np.array(new['palettes'][1:15],np.uint16)
rgb=np.stack(((colors&7)*255//7,((colors>>3)&7)*255//7,(colors>>6)*85),axis=1).astype(np.int32)
fresh=0
for r in new['pose_library'][::2]:
 name=roster[r['fighter']].get('key',roster[r['fighter']]['name'].lower());lib=R/f'assets/resources/fighters/{name}'
 metadata=json.loads((lib/'poses.json').read_text())[r['pose']]
 if metadata.get('purpose')!='original victory variant':continue
 im=Image.open(lib/f"pose-{r['pose']:03}.png").convert('RGBA')
 w=int(np.ceil(im.width*25/32));h=int(np.ceil(im.height*5/7))
 im=im.resize((w,h),Image.Resampling.NEAREST);a=np.asarray(im);pixels=np.argmin(((a[:,:,:3,None].astype(np.int32)-rgb.T[None,None,:,:])**2).sum(axis=2),axis=2)+1
 pixels[a[:,:,3]==0]=0;pixels=np.pad(pixels,((0,0),(0,w%2)))
 expected=((pixels[:,::2]<<4)|pixels[:,1::2]).astype('uint8').tobytes()
 at=new['archive_fighters'][r['fighter']][0]+r['offset']-new['sprite_offset']
 assert after[at:at+r['bytes']]==expected,(name,r['pose'],'new original pixels')
 fresh+=1
report=dict(passed=True,retained_pose_images_identical=poses,original_sound_clips_identical=len(old['audio_sfx_clips']),
 all_stage_and_music_bytes_identical=True,all_story_pages_and_audio_identical=True,all_intro_images_and_audio_identical=True,
 all_selection_animation_and_VS_assets_identical=True,
 new_original_victory_art_poses=fresh,all_pose_row_bounds_verified=bounds_checked,victory_BRR_components_verified=components,
 row_bounds_bytes_saved=old['row_bounds_bytes']-new['row_bounds_bytes'],
 rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest())
(O/'content-preservation-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
