"""Encode opponent soundtracks and resident frontend music."""
import hashlib,json,subprocess
from audio_encode4 import encode4_continuous
MUSIC_SLOT=0x280000
FRONTEND_MUSIC_SLOT=0x340000
RATE=15180

def generate(root,out):
 mapping=json.loads((root/'assets/music-map.json').read_text());segments=[];tracks=[];sizes=[]
 roster=json.loads((root/'assets/fighters.json').read_text())
 flacs=json.loads((root/'assets/music/flac-source-map.json').read_text())
 assert flacs['passed'] and not flacs['missing']
 sources=[]
 for f in roster:
  files=[]
  for part in (0,1):
   # Prefer the user's identified names; retain verified source-number
   # mappings for tracks that have not yet been identified by listening.
   label=f['name'].lower().replace(' ','').replace('-','')
   named=root/'assets/music/flac'/f"{label}_{'intro' if part==0 else 'loop'}.flac"
   files.append(named if named.exists() else root/'assets/music/flac'/flacs['files'][f"S{mapping['tracks'][f['name']]}{part}"])
  sources.append((f['name'],files,1))
 sources += [('Character select',[root/'assets/music/flac/select.flac'],0),('Versus',[root/'assets/music/flac/versus.flac'],None)]
 from export_intro import announcement
 sources += [('Opening',[root/'assets/music/flac/S150.flac'],None),('Title call',[announcement()],None)]
 front_address=FRONTEND_MUSIC_SLOT
 for i,(label,files,loop_part) in enumerate(sources):
  slot=MUSIC_SLOT if i<len(roster) or i==len(roster)+2 else front_address
  blob=bytearray();first=len(segments);loop=255
  for part,path in enumerate(files):
   name=path.name if path.suffix=='.genh' else path.name+'-'+hashlib.sha256(path.read_bytes()).hexdigest()[:12]
   rawfile=out/(name+'.u8')
   if not rawfile.exists():subprocess.run(['ffmpeg','-v','error','-y','-i',str(path),'-ac','1','-ar',str(RATE),'-f','u8',str(rawfile)],check=True)
   if part==loop_part:loop=len(segments)
   raw=rawfile.read_bytes()
   for start in range(0,len(raw),240000):
    cached=out/f'{name}-{start}.ad4'
    if not cached.exists():cached.write_bytes(encode4_continuous(raw[start:start+240000]))
    packed=cached.read_bytes();segments.append(dict(source=path.name,offset=slot+len(blob),quads=len(packed)//4));blob.extend(packed)
  if i<len(roster) or i==len(roster)+2:assert slot+len(blob)<=FRONTEND_MUSIC_SLOT,(label,len(blob))
  else:front_address+=len(blob);assert front_address<=0x380000
  (out/f'music-{i}.bin').write_bytes(blob);tracks.append([first,len(segments),loop]);sizes.append(len(blob))
  print('Music bank',label,len(blob),flush=True)
 assert len(segments)<255
 return segments,tracks,sizes
