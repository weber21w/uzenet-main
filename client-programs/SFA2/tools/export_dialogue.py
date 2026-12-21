"""Pack original story exchanges into one 1 MiB graphic/music bank.

Only the single-player ordered matchup selects a scene. The inactive first
fighter bank holds its pages until normal fighter loading replaces it.
"""
import hashlib,json,re,struct,subprocess
from pathlib import Path
import numpy as np
from PIL import Image
from audio_encode4 import encode4_continuous
from frontend_palette import choose,indexer,page as palette_page
from shared_palette import rgb
from export_frontend import colors as frontend_colors
from video_layout import SOURCE_ROWS
from dialogue_text import foreground, ending_foreground, FONT
R=Path(__file__).resolve().parents[1]
RATE=15180;BANK=262144;GRAPHICS=25600;MAP_BYTES=18*19;AUDIO_BASE=800000

def generate(out,meta):
 path=out/'WALK.DAT';data=bytearray(path.read_bytes())
 backups=['audio_assets.h','archive_assets.h','fmv_assets.h']
 if 'dialogue_disk' in meta:
  base=json.loads((out/'dialogue-base-meta.json').read_text());del data[base['archive_bytes']:]
  raw=(out/'dialogue-base-directory.bin').read_bytes();o=base['archive_audio_directory'];data[o:o+len(raw)]=raw
  for name in backups:(out/name).write_text((out/(name+'.before-dialogue')).read_text())
  meta=base
 else:
  (out/'dialogue-base-meta.json').write_text(json.dumps(meta))
  (out/'dialogue-base-directory.bin').write_bytes(data[meta['archive_audio_directory']:meta['archive_audio_directory']+meta['boot_directory_bytes']])
  for name in backups:(out/(name+'.before-dialogue')).write_text((out/name).read_text())
 assert len(data)==meta['archive_bytes']
 source=json.loads((R/'assets/resources/combat/dialogue.json').read_text())
 assert source['source_rom_sha256']==hashlib.sha256((R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()).hexdigest()
 roster=json.loads((R/'assets/fighters.json').read_text());names=[f.get('key',f['name'].lower()) for f in roster]
 music={};segment_bytes=None
 for name in ('standard','sagat'):
  raw=subprocess.check_output(['ffmpeg','-v','error','-i',str(R/f'assets/resources/audio/dialogue-{name}.wav'),'-ac','1','-ar',str(RATE),'-f','u8','-'])
  raw=(raw+bytes([128])*(20*RATE))[:20*RATE]
  music[name]=[encode4_continuous(raw[n*5*RATE:(n+1)*5*RATE]) for n in range(4)]
  assert len({len(v) for v in music[name]})==1
  segment_bytes=len(music[name][0]);assert GRAPHICS+segment_bytes<=BANK
 endings=json.loads((R/'assets/resources/combat/endings.json').read_text())
 all_scenes=source['scripts']+endings['scripts']
 lookup=bytearray(MAP_BYTES*2);counts=bytearray();disk=len(data);cases=[];colors=frontend_colors(out,meta)
 for i,scene in enumerate(all_scenes):
  player=names.index(scene['player']);opponent=names.index(scene['opponent']) if 'opponent' in scene else -1;count=len(scene['pages']);assert 0<count<=31
  pair=player*18+opponent if opponent>=0 else 324+player;assert lookup[pair*2:pair*2+2]==bytes(2);struct.pack_into('<H',lookup,pair*2,(count<<8)|(i+1));counts.append(count)
  offset=meta['archive_stages'][opponent]+GRAPHICS;raw=np.frombuffer(data[offset:offset+GRAPHICS],np.uint8).reshape(128,200)
  pixels=np.empty((128,400),np.uint8);pixels[:,::2]=raw>>4;pixels[:,1::2]=raw&15
  background=Image.fromarray(colors[pixels[SOURCE_ROWS,120:280]].astype('uint8')).convert('RGBA')
  frames=[]
  layouts=[]
  for page_index,frame in enumerate(scene['pages']):
   art=R/frame['art'];assert hashlib.sha256(art.read_bytes()).hexdigest()==frame['art_sha256']
   original,layout=foreground(scene,page_index) if opponent>=0 else ending_foreground(scene,page_index);layouts.append(layout)
   image=background.copy() if opponent>=0 else Image.new('RGBA',(160,118));image.alpha_composite(original);frames.append(image)
  palette=choose([(v,1) for v in frames],meta['palettes']);encode=indexer(palette)
  assert count*GRAPHICS<=AUDIO_BASE and AUDIO_BASE+4*segment_bytes<=4*BANK
  bank=bytearray(4*BANK)
  for n in range(count):
   a=np.ones((128,400),np.uint8);a[SOURCE_ROWS,120:280]=encode(frames[n])
   bank[n*GRAPHICS:(n+1)*GRAPHICS]=palette_page(((a[:,::2]<<4)|a[:,1::2]).tobytes(),palette)
   frames[n].save(out/f'dialogue-{scene["player"]}-{scene.get("phase","ending")}-{n}.png')
  if opponent<0:
   raw=subprocess.check_output(['ffmpeg','-v','error','-ss',str(max(0,(scene['pages'][0]['capture_field']-1001)/60)),'-i',str(R/scene['music']),'-ac','1','-ar',str(RATE),'-f','u8','-'])
   raw=(raw+bytes([128])*(20*RATE))[:20*RATE]
   audio_parts=[encode4_continuous(raw[n*5*RATE:(n+1)*5*RATE]) for n in range(4)]
  else:audio_parts=music['sagat' if scene['player']=='sagat' and scene['phase']==1 else 'standard']
  for n,audio in enumerate(audio_parts):
   begin=AUDIO_BASE+n*len(audio);bank[begin:begin+len(audio)]=audio
  data.extend(bank)
  cases.append(dict(player=player,opponent=opponent,phase=scene.get('phase',2),entry=i+1,pages=count,disk_offset=disk+i*4*BANK,palette=palette,text_layouts=layouts))
 idle=[int(v) for v in re.findall(r'\d+',re.search(r'MENU_IDLE_RANGES (.*)',(out/'menu_assets.h').read_text())[1])]
 idle_bytes=b''.join(struct.pack('<HB',*idle[n:n+2]) for n in range(0,len(idle),2))
 map_payload=lookup
 (out/'menu_assets.h').write_text((out/'menu_assets.h').read_text().split('#define MENU_IDLE_COUNTS')[0]+'#define MENU_IDLE_COUNTS {'+','.join(map(str,idle[1::2]))+'}\n')
 map_disk=len(data);data.extend(map_payload)
 old=(out/'dialogue-base-directory.bin').read_bytes();segments=len(meta['audio_segments']);tracks=len(meta['audio_tracks']);assert tracks==22
 new_segments=[dict(source='original-dialogue',offset=meta['sprite_offset']+AUDIO_BASE+n*segment_bytes,quads=segment_bytes//4) for n in range(4)]
 seg=old[:segments*6]+b''.join(struct.pack('<IH',v['offset'],v['quads']) for v in new_segments)
 track=old[segments*6:meta['fighter_directory_delta']]+bytes([segments,segments+4,segments,segments,segments+3,255])
 tables=old[meta['fighter_directory_delta']:meta['boot_plan_delta']]
 delta=len(seg)+len(track)-meta['fighter_directory_delta'];plan_delta=meta['boot_plan_delta']+delta
 plan=list(map(tuple,meta['boot_plan']));directory_bytes=plan_delta+(len(plan)+1)*12;slot=0x3cf000+directory_bytes
 plan.append((map_disk,slot,len(map_payload)));directory=seg+track+tables+b''.join(struct.pack('<III',*p) for p in plan)
 assert len(directory)==directory_bytes and slot+len(map_payload)<=0x3cf800
 start=meta['archive_audio_directory'];assert start+len(directory)<=min(p[0] for p in plan if p[0]>start)
 data[start:start+len(directory)]=directory
 meta.update(dialogue_disk=disk,dialogue_slot=slot,dialogue_map_disk=map_disk,dialogue_cases=cases[:24],ending_cases=cases[24:],archive_bytes=len(data),boot_plan=plan,boot_plan_delta=plan_delta,boot_directory_bytes=len(directory),fighter_directory_delta=meta['fighter_directory_delta']+delta,music_directory_delta=meta['music_directory_delta']+delta)
 meta['audio_segments']+=new_segments;meta['audio_tracks'] += [[segments,segments+4,segments],[segments,segments+3,255]]
 def defines(file,values):
  s=(out/file).read_text()
  for k,v in values.items():
   s,n=re.subn(r'(?m)^#define '+k+r' .*$',f'#define {k} {v}',s);assert n==1,k
  (out/file).write_text(s)
 defines('audio_assets.h',dict(AUDIO_SEGMENT_COUNT=len(meta['audio_segments']),AUDIO_TRACKS='{'+','.join('{'+','.join(map(str,r))+'}' for r in meta['audio_tracks'])+'}',AUDIO_SEGMENTS='{'+','.join('{%dUL,%d}'%(r['offset'],r['quads']) for r in meta['audio_segments'])+'}'))
 defines('archive_assets.h',dict(ARCHIVE_BYTES=str(len(data))+'UL',AUDIO_DIRECTORY_BYTES=len(directory),FIGHTER_DIRECTORY_SLOT=f'(AUDIO_DIRECTORY_SLOT+{meta["fighter_directory_delta"]}UL)',MUSIC_DIRECTORY_SLOT=f'(AUDIO_DIRECTORY_SLOT+{meta["music_directory_delta"]}UL)',BOOT_PLAN_SLOT=f'(AUDIO_DIRECTORY_SLOT+{plan_delta}UL)',BOOT_PLAN_COUNT=len(plan),BOOT_BYTES=str(sum(p[2] for p in plan)+len(directory))+'UL'))
 defines('fmv_assets.h',dict(BOOT_RESIDENT_BYTES=str(sum(p[2] for p in plan[4:]))+'UL'))
 (out/'dialogue_assets.h').write_text(f'#define DIALOGUE_DISK {disk}UL\n#define DIALOGUE_SLOT {slot}UL\n#define MENU_RANGE_SLOT {slot+len(lookup)+len(counts)}UL\n')
 path.write_bytes(data);(out/'assets.json').write_text(json.dumps(meta,indent=2))
 (out/'dialogue-checks.json').write_text(json.dumps(dict(passed=True,cases=cases,source_rom_sha256=source['source_rom_sha256'],page_hold_ticks=300,scene_count=len(cases),page_count=sum(v['pages'] for v in cases),bank_bytes=4*BANK,music_segment_bytes=segment_bytes,directory_bytes=len(directory),map_bytes=len(lookup),map_end=slot+len(lookup),omitted=source['omitted'],mode='single-player ordered matchups only',text_rendering='Native 1:1 proportional 6x8 bitmap font; original wording rewrapped',font_source=str(FONT.relative_to(R.parents[1])),font_sha256=hashlib.sha256(FONT.read_bytes()).hexdigest()),indent=2))
 return meta

if __name__=='__main__':
 import os
 out=Path(os.environ.get('SFA2_OUTPUT',R/'build/audio-fifo'));generate(out,json.loads((out/'assets.json').read_text()))
