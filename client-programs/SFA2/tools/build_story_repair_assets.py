"""Repack an unextended story checkpoint with current cues and scene loading."""
import argparse,json,shutil
from pathlib import Path
from export_voice_extension import generate as voices
from compact_scenes import generate as scenes
from stage_menu_preload import generate as menu
from stage_story_audio import generate as music
p=argparse.ArgumentParser();p.add_argument('--base',type=Path,required=True);p.add_argument('--out',type=Path,required=True)
a=p.parse_args();base,out=a.base.resolve(),a.out.resolve();assert base!=out;out.mkdir(exist_ok=True,parents=True)
for f in base.iterdir():
 if f.is_file()and(f.suffix in('.h','.inc')or f.name in('assets.json','roster-assets.json')):shutil.copyfile(f,out/f.name)
for n in('WALK.DAT','SFA2.DAT'):(out/n).unlink(missing_ok=True)
(out/'WALK.DAT').symlink_to((base/'SFA2.DAT').resolve())
m=json.loads((out/'assets.json').read_text())
for generate in(voices,scenes,menu,music):m=generate(out,m)
(out/'SFA2.DAT').symlink_to('WALK.DAT')
print(json.dumps(dict(archive_bytes=m['archive_bytes'],voice_clips=len(m['audio_sfx_clips']),music=m['story_music_layout'])))
