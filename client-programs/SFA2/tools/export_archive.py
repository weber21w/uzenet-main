"""Append disk-only banks to the PackRom dependency, beyond resident SPI data."""
import json,struct

def generate(out,meta):
 path=out/'WALK.DAT';archive=bytearray(path.read_bytes());entries=[]
 from pathlib import Path
 from export_stages import generate as stages
 stage_data=stages(Path(__file__).resolve().parents[1],out,meta)
 # Reference resident layout; runtime loads the chosen stage at fight entry.
 archive[meta['bg_offset']:meta['bg_offset']+25600]=stage_data[1][:25600]
 archive[meta['super_background_offset']:meta['super_background_offset']+25600]=stage_data[1][25600:]
 for i,size in enumerate(meta['fighter_bank_sizes']):
  offsets=[]
  for kind in ('normal','alternate'):
   data=(out/f'fighter-{i}-{kind}.bin').read_bytes();assert len(data)==size
   offsets.append(len(archive));archive.extend(data)
  entries.append([*offsets,size])
 meta['archive_fighters']=entries;meta['archive_bytes']=len(archive)
 stage_offsets=[]
 for data in stage_data:stage_offsets.append(len(archive));archive.extend(data)
 meta['archive_stages']=stage_offsets;meta['archive_bytes']=len(archive)
 music=[]
 for i,size in enumerate(meta['audio_music_sizes']):
  data=(out/f'music-{i}.bin').read_bytes();assert len(data)==size
  music.append([len(archive),size]);archive.extend(data)
 meta['archive_music']=music;meta['archive_bytes']=len(archive)
 from export_intro import generate as intro
 pages,script,skip=intro(out,meta)
 intro_offset=len(archive);archive.extend(pages)
 script_offset=len(archive);archive.extend(script)
 script_slot=meta['sprite_offset']+40*25600
 assert script_slot+len(script)<=meta['sprite_offset']+2*524288
 meta.update(archive_intro=intro_offset,intro_bytes=len(pages),archive_scene_script=script_offset,scene_script_slot=script_slot,scene_script_bytes=len(script))
 (out/'scene_assets.h').write_text(f'#define INTRO_DISK_OFFSET {intro_offset}UL\n#define INTRO_BYTES {len(pages)}UL\n#define SCENE_DISK_OFFSET {script_offset}UL\n#define SCENE_SLOT {script_slot}UL\n#define SCENE_BYTES {len(script)}\n#define INTRO_SKIP {skip}\n#define INTRO_MUSIC_DISK {music[20][0]}UL\n#define INTRO_MUSIC_BYTES {music[20][1]}UL\n#define TITLE_CALL_DISK {music[21][0]}UL\n#define TITLE_CALL_BYTES {music[21][1]}UL\n#define TITLE_CALL_SLOT {meta["audio_segments"][meta["audio_tracks"][21][0]]["offset"]}UL\n')
 from export_frontend import versus
 vs_offsets=[]
 for data in versus(out,meta,stage_data):vs_offsets.append(len(archive));archive.extend(data)
 meta['archive_versus']=vs_offsets;meta['archive_bytes']=len(archive)
 from export_menu_cache import generate as menu_cache
 menu=menu_cache(out,meta);meta['archive_menu_idle']=len(archive);archive.extend(menu);meta['archive_bytes']=len(archive)
 meta['archive_audio_directory']=len(archive)
 directory=b''.join(struct.pack('<IH',s['offset'],s['quads']) for s in meta['audio_segments'])+bytes(v for row in meta['audio_tracks'] for v in row)
 meta['fighter_directory_delta']=len(directory)
 directory+=b''.join(struct.pack('<4I',*bank,stage) for bank,stage in zip(entries,stage_offsets))
 meta['music_directory_delta']=len(directory)
 directory+=b''.join(struct.pack('<2I',*entry) for entry in music)
 archive.extend(directory);meta['archive_bytes']=len(archive)
 path.write_bytes(archive)
 (out/'archive_assets.h').write_text('#define ARCHIVE_BYTES '+str(len(archive))+'UL\n#define ARCHIVE_FIGHTERS {'+','.join('{'+','.join(str(v)+'UL' for v in r)+'}' for r in entries)+'}\n')
 with (out/'archive_assets.h').open('a') as f:f.write('#define ARCHIVE_STAGES {'+','.join(str(v)+'UL' for v in stage_offsets)+'}\n')
 with (out/'archive_assets.h').open('a') as f:f.write('#define ARCHIVE_MUSIC {'+','.join('{'+','.join(str(v)+'UL' for v in r)+'}' for r in music)+'}\n#define MUSIC_SLOT '+str(meta['audio_music_slot'])+'UL\n')
 assert vs_offsets==[vs_offsets[0]+i*25600 for i in range(len(vs_offsets))]
 with (out/'archive_assets.h').open('a') as f:f.write('#define ARCHIVE_VERSUS_BASE '+str(vs_offsets[0])+'UL\n')
 with (out/'archive_assets.h').open('a') as f:f.write('#define ARCHIVE_VERSUS {'+','.join(str(v)+'UL' for v in vs_offsets)+'}\n')
 with (out/'archive_assets.h').open('a') as f:f.write('#define ARCHIVE_MENU_IDLE '+str(meta['archive_menu_idle'])+'UL\n')
 with (out/'archive_assets.h').open('a') as f:f.write(f'#define ARCHIVE_AUDIO_DIRECTORY {meta["archive_audio_directory"]}UL\n#define AUDIO_DIRECTORY_BYTES {len(directory)}\n#define AUDIO_DIRECTORY_SLOT 0x3cf000UL\n')
 with (out/'archive_assets.h').open('a') as f:f.write(f'#define FIGHTER_DIRECTORY_SLOT (AUDIO_DIRECTORY_SLOT+{meta["fighter_directory_delta"]}UL)\n')
 with (out/'archive_assets.h').open('a') as f:f.write(f'#define MUSIC_DIRECTORY_SLOT (AUDIO_DIRECTORY_SLOT+{meta["music_directory_delta"]}UL)\n')
 (out/'assets.json').write_text(json.dumps(meta,indent=2))
