"""Attach the measured streaming packets and a resident-only boot copy plan."""
import json,struct,re,subprocess,hashlib
from pathlib import Path
from game_resources import movie_dir,RESOURCES
R=Path(__file__).resolve().parents[1]
def generate(out,meta):
 movie=(movie_dir()/'FMV.DAT').read_bytes()
 frames=(len(movie)-512)//10240
 first,end,_=meta['audio_tracks'][20]
 assert end-first==4
 path=out/'WALK.DAT'
 data=bytearray(path.read_bytes())
 # Idempotent for incremental development; full exports rebuild this tail.
 offset=(meta['archive_audio_directory']+meta['boot_directory_bytes']+511)&~511
 del data[offset:]
 data.extend(bytes(offset-len(data)))
 directory=meta['archive_audio_directory']
 # Keep the skip track independent of the streamed ADPCM decoder state.
 from audio_encode4 import encode4_continuous
 raw=subprocess.check_output(['ffmpeg','-v','error','-i',str(RESOURCES/'audio/title-announcement.wav'),'-ac','1','-ar','15180','-f','u8','-'])
 cached=out/('title-call-'+hashlib.sha256(raw).hexdigest()[:12]+'.ad4')
 if not cached.exists():cached.write_bytes(encode4_continuous(raw))
 call_data=cached.read_bytes();call=[len(data),len(call_data)];data.extend(call_data)
 (out/'music-21.bin').write_bytes(call_data)
 meta['archive_music'][21]=call;meta['audio_music_sizes'][21]=len(call_data)
 call_index=meta['audio_tracks'][21][0];call_segment=meta['audio_segments'][call_index]
 call_segment['quads']=len(call_data)//4
 data[directory+call_index*6:directory+(call_index+1)*6]=struct.pack('<IH',call_segment['offset'],call_segment['quads'])
 pos=directory+meta['music_directory_delta']+21*8
 data[pos:pos+8]=struct.pack('<II',*call)
 offset=(len(data)+511)&~511;data.extend(bytes(offset-len(data)))
 data[directory+first*6:directory+end*6]=movie[:24]
 for i in range(4):
  address,quads=struct.unpack_from('<IH',movie,i*6)
  meta['audio_segments'][first+i].update(offset=address,quads=quads)
 # Put the title call first so Start can jump to the announcement immediately.
 call=meta['archive_music'][21]
 call_slot=meta['audio_segments'][meta['audio_tracks'][21][0]]['offset']
 shared=meta['sprite_offset']+2*524288
 select,versus=meta['archive_music'][18:20]
 plan=[(call[0],call_slot,call[1]),(0,0,16),
  (meta['title_offset'],meta['sprite_offset']+18*25600,25600),
  (meta['ui_disk_offset'],meta['ui_slot'],meta['ui_bytes']),
  (meta['announcer_disk_offset'],meta['announcer_slot'],meta['announcer_bytes']),
  (meta['archive_menu_idle'],meta['menu_idle_slot'],meta['menu_idle_bytes']),
  (select[0],0x340000,select[1]+versus[1]),
  (shared,shared,meta['super_background_offset']-shared)]
 # Five additional sectors per packet hold resident bytes. This avoids FAT
 # seeks between distant movie and asset banks; zero-sized sectors are padding.
 chunks=[]
 for source,destination,size in plan[4:]:
  for pos in range(0,size,506):
   part=data[source+pos:source+min(pos+506,size)]
   chunks.append(struct.pack('<IH',destination+pos,len(part))+part.ljust(506,b'\0'))
 assert len(chunks)<=frames*5
 for i in range(frames):
  data.extend(movie[512+i*10240:512+(i+1)*10240])
  for j in range(5):data.extend(chunks[i*5+j] if i*5+j<len(chunks) else bytes(512))
 plan_offset=directory+meta['boot_plan_delta']
 data[plan_offset:plan_offset+len(plan)*12]=b''.join(struct.pack('<III',*p) for p in plan)
 from export_sparks import append as append_sparks
 append_sparks(out,data,meta["palettes"],meta["boot_directory_bytes"])
 path.write_bytes(data)
 meta.update(archive_fmv=offset,archive_bytes=len(data),boot_plan=plan,fmv_frames=frames)
 header=out/'archive_assets.h';s=header.read_text()
 for k,v in dict(ARCHIVE_BYTES=f'{len(data)}UL',BOOT_PLAN_COUNT=str(len(plan)),BOOT_BYTES=f'{sum(p[2] for p in plan)+meta["boot_directory_bytes"]}UL').items():
  s=re.sub(r'#define '+k+r' [^\n]+',f'#define {k} {v}',s)
 header.write_text(s)
 (out/'fmv_assets.h').write_text(f'#define FMV_DISK {offset}UL\n#define FMV_FRAMES {frames}\n#define FMV_FRAME_BYTES 10240UL\n#define FMV_DISK_FRAME_BYTES 12800UL\n#define BOOT_RESIDENT_BYTES {sum(p[2] for p in plan[4:])}UL\n')
 (out/'assets.json').write_text(json.dumps(meta,indent=2))
 return meta
if __name__=='__main__':
 o=R/'build/audio-fifo';generate(o,json.loads((o/'assets.json').read_text()))
