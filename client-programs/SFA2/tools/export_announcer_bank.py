"""Package the supplied announcer WAVs as a permanent SPI bank and directory."""
import hashlib,json,math,re,struct,subprocess,wave
from pathlib import Path
import numpy as np
from audio_codec import encode_precedent,decode_precedent

ROOT=Path(__file__).resolve().parents[1];RATE=15180;SLOT=0x3b2000
NAMES=('round','1','2','3','fight','ko','time_over','you_win','draw_game','game_over')
MISC=('hit_light','hit_med','hit_hard','hit_hard2','block_light','block_med','block_hard','dizzy','super_charge','super_ko','super_level','gui_move','gui_select')

def convert(path):
 raw=subprocess.check_output(['ffmpeg','-v','error','-i',str(path),'-ac','1','-ar',str(RATE),'-f','f32le','-'])
 a=np.frombuffer(raw,dtype='<f4').astype(np.float64);peak=float(np.max(np.abs(a)));rms=float(np.sqrt(np.mean(a*a)))
 assert rms>0 and np.isfinite(a).all(),path
 # Match the previously boosted call level, with headroom for every source.
 gain=min(10**(-18/20)/rms,.88/peak)
 pcm=np.rint(128+a*128*gain).astype(np.uint8).tobytes();pcm+=bytes([128])*(-len(pcm)%8)
 return pcm,dict(source_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),gain_db=20*math.log10(gain),source_peak=peak,source_rms_db=20*math.log10(rms))

def generate(out,meta,fresh=False):
 clips=[c for c in meta['audio_sfx_clips'] if c['fighter'] not in ('Announcer','Misc')];base=len(clips)
 assert [c['id'] for c in clips]==list(range(base))
 count=base+len(NAMES)+len(MISC);payload=bytearray();address=SLOT+count*8
 for name,group in [(n,'Announcer') for n in NAMES]+[(n,'Misc') for n in MISC]:
  path=ROOT/'assets/sfx'/('misc' if group=='Misc' else group)/(name+'.wav');pcm,quality=convert(path);data=encode_precedent(pcm,2)
  clip=dict(id=len(clips),fighter=group,number=len(clips)-base,name=group.lower()+'-'+name,label=name,event=group.lower(),source=path.relative_to(ROOT).as_posix(),offset=address+len(payload),bytes=len(data),pairs=len(data)//2,first0=data[0],first1=data[1],samples=len(pcm),seconds=len(pcm)/RATE,**quality)
  clips.append(clip);payload.extend(data)
  with wave.open(str(out/(clip['name']+'-uzebox.wav')),'wb') as w:
   decoded=decode_precedent(data,2,len(pcm));w.setparams((1,1,RATE,len(decoded),'NONE','not compressed'));w.writeframes(decoded)
 directory=b''.join(struct.pack('<IHBB',c['offset'],c['pairs'],c['first0'],c['first1']) for c in clips)
 ko_slot=SLOT+len(directory)+len(payload)
 bank=directory+payload+(ROOT/'assets/effects/super-ko.bin').read_bytes()
 assert SLOT+len(bank)<=0x3cf000 and count<255
 assert meta['asset_bytes']<=0x280000,'Shared combat tables overlap stage music'
 assert meta['ui_slot']+meta['ui_bytes']<=SLOT
 offset=meta['archive_bytes'] if fresh else meta.get('announcer_disk_offset',meta['archive_bytes'])
 # A boot copy list lives beside the audio directory in SPI. Keeping these
 # 32-bit archive/address/length triples out of AVR code pays for the player.
 directory_bytes=meta['music_directory_delta']+len(meta['archive_music'])*8
 with (out/'WALK.DAT').open('rb') as f:
  f.seek(meta['archive_audio_directory']);boot_directory=f.read(directory_bytes)
 with (out/'WALK.DAT').open('r+b') as f:f.seek(offset);f.write(bank);f.truncate()
 meta.update(announcer_disk_offset=offset,announcer_slot=SLOT,announcer_bytes=len(bank),archive_bytes=offset+len(bank),audio_descriptor_offset=SLOT,audio_sfx_clips=clips,audio_sfx_bytes=sum(c['bytes'] for c in clips),announcer_base=base)
 header=out/'audio_assets.h';s=header.read_text()
 for key,value in [('AUDIO_DESCRIPTOR_OFFSET',str(SLOT)+'UL'),('AUDIO_ANNOUNCER_BASE',str(base)),('AUDIO_SFX_COUNT',str(count))]:s=re.sub(r'#define '+key+r' [^\n]+',f'#define {key} {value}',s)
 entries=','.join('{%dUL,%d,%d,%d}'%(c['offset'],c['pairs'],c['first0'],c['first1']) for c in clips)
 s=re.sub(r'#define AUDIO_SFX_CLIPS [^\n]+','#define AUDIO_SFX_CLIPS {'+entries+'}',s)
 s=re.sub(r'^#define (?:ANNOUNCER|MISC)_\w+ [^\n]+\n?','',s,flags=re.M)
 s+=''.join(f'#define ANNOUNCER_{name.upper()} {base+i}\n' for i,name in enumerate(NAMES))
 s+=''.join(f'#define MISC_{name.upper()} {base+len(NAMES)+i}\n' for i,name in enumerate(MISC))
 s=re.sub(r'^#define AUDIO_LEVEL_UP [^\n]+\n?','',s,flags=re.M)
 s+='#define AUDIO_LEVEL_UP MISC_SUPER_LEVEL\n'
 header.write_text(s)
 select,versus=meta['archive_music'][18:20];assert select[0]+select[1]==versus[0]
 shared=meta['sprite_offset']+2*524288
 opening,call=meta['archive_music'][20:22]
 call_slot=meta['audio_segments'][meta['audio_tracks'][21][0]]['offset']
 plan=[(0,0,16),(meta['ui_disk_offset'],meta['ui_slot'],meta['ui_bytes']),
       (shared,shared,meta['super_background_offset']-shared),
       (offset,SLOT,len(bank)),(meta['archive_menu_idle'],meta['menu_idle_slot'],meta['menu_idle_bytes']),
       (meta['archive_intro'],meta['sprite_offset'],meta['intro_bytes']),
       (meta['title_offset'],meta['sprite_offset']+18*25600,25600),
       (meta['archive_scene_script'],meta['scene_script_slot'],meta['scene_script_bytes']),
       (opening[0],0x280000,opening[1]),(call[0],call_slot,call[1]),
       (select[0],0x340000,select[1]+versus[1])]
 boot_directory+=b''.join(struct.pack('<III',*entry) for entry in plan)
 meta.update(archive_audio_directory=offset+len(bank),boot_plan=plan,boot_plan_delta=directory_bytes,boot_directory_bytes=len(boot_directory))
 with (out/'WALK.DAT').open('ab') as f:f.write(boot_directory)
 meta['archive_bytes']+=len(boot_directory)
 (out/'announcer_assets.h').write_text(f'#define ANNOUNCER_DISK_OFFSET {offset}UL\n#define ANNOUNCER_SLOT {SLOT}UL\n#define ANNOUNCER_BYTES {len(bank)}UL\n#define KO_BG_SLOT {ko_slot}UL\n#define ARCHIVE_FRONTEND_MUSIC {select[0]}UL\n#define FRONTEND_MUSIC_BYTES {select[1]+versus[1]}UL\n')
 header=out/'archive_assets.h';s=header.read_text()
 for key,value in [('AUDIO_DIRECTORY_SLOT','0x3cf000UL'),('ARCHIVE_BYTES',str(meta['archive_bytes'])+'UL'),('ARCHIVE_AUDIO_DIRECTORY',str(meta['archive_audio_directory'])+'UL'),('AUDIO_DIRECTORY_BYTES',str(len(boot_directory)))]:s=re.sub(r'#define '+key+r' [^\n]+',f'#define {key} {value}',s)
 s=re.sub(r'^#define BOOT_\w+ [^\n]+\n?','',s,flags=re.M)
 s+=f'#define BOOT_PLAN_SLOT (AUDIO_DIRECTORY_SLOT+{directory_bytes}UL)\n#define BOOT_PLAN_COUNT {len(plan)}\n#define BOOT_BYTES {sum(e[2] for e in plan)+len(boot_directory)}UL\n'
 header.write_text(s)
 (out/'assets.json').write_text(json.dumps(meta,indent=2))
 report=dict(sample_rate=RATE,target_rms_db=-18,peak_limit=.88,bank_bytes=len(bank),clips=clips[base:],unused_files=sorted(p.name for p in (ROOT/'assets/sfx/Announcer').glob('*.wav') if p.stem not in NAMES))
 (out/'announcer-manifest.json').write_text(json.dumps(report,indent=2));print('Permanent announcer bank:',len(bank),'bytes;',len(NAMES),'clips')
 return meta

if __name__=='__main__':
 out=ROOT/'build/audio-fifo';generate(out,json.loads((out/'assets.json').read_text()))
