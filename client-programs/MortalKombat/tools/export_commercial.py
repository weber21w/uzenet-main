"""SFA2-style sector packets: real-time raw4 movie plus opportunistic boot data.

Stream the soundtrack through SFA2 ADPCM4. Keep the original ad through its fade to black,
excluding the uploader's subscribe card. The original MP4 is never modified.
"""
import hashlib, json, struct, subprocess
from pathlib import Path
from audio_encode4 import encode4_continuous
import numpy as np
from PIL import Image

R=Path(__file__).resolve().parents[1];O=R/'build/actors';C=R/'build/commercial';C.mkdir(exist_ok=True)
source=R/'assets/commercial.mp4';end=29.5;fps=15;frames=int(end*fps)
probe=json.loads(subprocess.check_output(['ffprobe','-v','error','-show_streams','-show_format','-of','json',str(source)]))
v=next(s for s in probe['streams'] if s['codec_type']=='video');crop_h=v['height'];crop_w=crop_h*4//3;crop_x=(v['width']-crop_w)//2
front=(O/'FRONT.DAT').read_bytes();audio=(O/'AUDIO.DAT').read_bytes();am=json.loads((O/'audio.json').read_text())
resident=front+audio[:am['resident_bytes']]
movie_bytes=20*512;extra=3;packet_bytes=(20+extra)*512
queue_base=(len(front)+511)&~511
queue_frames=next((n for n in (32,16,8) if queue_base+n*movie_bytes<=am['base']),0)
assert queue_frames>=8, "Movie queue overlaps preload banks"
cache=C/(hashlib.sha256(source.read_bytes()).hexdigest()[:16]+'-29.5-raw4-box106x80.bin')
if not cache.exists():
 raw=subprocess.check_output(['ffmpeg','-v','error','-i',str(source),'-t',str(end),'-vf',f'crop={crop_w}:{crop_h}:{crop_x}:0,fps=15,scale=106:80:flags=lanczos,pad=160:128:26:24','-frames:v',str(frames),'-pix_fmt','rgb24','-f','rawvideo','-'])
 images=np.frombuffer(raw,np.uint8).reshape(frames,128,160,3);values=np.arange(256)
 colors=np.stack(((values&7)*255/7,((values>>3)&7)*255/7,(values>>6)*85),axis=-1)
 distance=((colors[:,None,:]-colors[None,:,:])**2).sum(2);converted=bytearray()
 for i,im in enumerate(images):
  a=im.astype(np.float64);dac=(np.rint(a[:,:,0]*7/255).astype(np.uint16)|np.rint(a[:,:,1]*7/255).astype(np.uint16)<<3|np.rint(a[:,:,2]*3/255).astype(np.uint16)<<6)
  hist=np.bincount(dac.ravel(),minlength=256);chosen=[0,255];best=distance[:,chosen].min(1)
  while len(chosen)<16:
   cost=(np.minimum(best[:,None],distance)*hist[:,None]).sum(0);cost[chosen]=np.inf
   chosen.append(int(cost.argmin()));best=np.minimum(best,distance[:,chosen[-1]])
  pixels=distance[:,chosen].argmin(1).astype(np.uint8)[dac]
  converted.extend(bytes(chosen)+struct.pack('<H',i)+bytes(494)+((pixels[4:124,::2]<<4)|pixels[4:124,1::2]).tobytes()+bytes(128))
  if i%75==0:print('commercial frame',i,flush=True)
 cache.write_bytes(converted)
video=cache.read_bytes();assert len(video)==frames*movie_bytes
raw=subprocess.check_output(['ffmpeg','-v','error','-i',str(source),'-t',str(end),'-map','0:a:0','-ac','1','-ar','15180','-f','u8','-'])
raw=raw[:frames*1012].ljust(frames*1012,b'\x80')
encoded=bytearray();segments=[];audio_slot=2949120
for start in range(0,len(raw),240000):
 chunk=raw[start:start+240000];ad4=C/(hashlib.sha256(chunk).hexdigest()[:20]+'.ad4')
 if not ad4.exists():ad4.write_bytes(encode4_continuous(chunk))
 data=ad4.read_bytes();segments.append((audio_slot+len(encoded),len(data)//4));encoded.extend(data)
assert len(encoded)==frames*506
(O/'COMMERCIAL.AD4').write_bytes(encoded)

base=sum((O/n).stat().st_size for n in ['MK.DAT','FRONT.DAT','AUDIO.DAT','WORLD.DAT','FATAL.DAT','BOSSES.DAT']);disk=(base+511)&~511
archive=bytearray(disk-base);pos=0
for i in range(frames):
 packet=bytearray(video[i*movie_bytes:(i+1)*movie_bytes])
 sound=encoded[i*506:(i+1)*506];packet[32:512]=sound[:480];packet[10192:10218]=sound[480:]
 archive.extend(packet)
 for _ in range(extra):
  # Never cross the frontend/audio address discontinuity in one record.
  limit=len(front) if pos<len(front) else len(resident)
  chunk=resident[pos:min(pos+506,limit)]
  address=pos if pos<len(front) else am['base']+pos-len(front)
  archive.extend(struct.pack('<IH',address,len(chunk))+chunk.ljust(506,b'\0'));pos+=len(chunk)
assert pos<=len(resident),(pos,len(resident))
(O/'COMMERCIAL.DAT').write_bytes(archive)
(O/'commercial_assets.h').write_text(f'#define MK_COMMERCIAL_BYTES {len(archive)}UL\n#define MK_COMMERCIAL_DISK {disk}UL\n#define MK_COMMERCIAL_FRAMES {frames}\n#define MK_COMMERCIAL_FRAME_BYTES {movie_bytes}UL\n#define MK_COMMERCIAL_PACKET_BYTES {packet_bytes}UL\n#define MK_COMMERCIAL_SECTORS {20+extra}\n#define MK_BOOT_BYTES {len(resident)}UL\n')
with (O/'commercial_assets.h').open('a') as h:
 h.write(f'#define MK_COMMERCIAL_QUEUE {queue_frames}\n#define MK_COMMERCIAL_QUEUE_BASE {queue_base}UL\n')
 h.write(f'#define MK_COMMERCIAL_AUDIO_SLOT {audio_slot}UL\n#define MK_COMMERCIAL_SEGMENTS {len(segments)}\n')
 h.write('static const struct {u32 address;u16 quads;} mk_commercial_segments[] PROGMEM={'+','.join('{%dUL,%d}'%v for v in segments)+'};\n')
meta=dict(source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),source_seconds=float(probe["format"]["duration"]),trim_end_seconds=end,frames=frames,fps=fps,playback_seconds=frames/fps,audio='ADPCM4 mono 15180 Hz',audio_bytes=len(encoded),audio_slot=audio_slot,audio_segments=segments,disk=disk,bytes=len(archive),frame_bytes=movie_bytes,packet_bytes=packet_bytes,resident_bytes=len(resident),interleaved_preload_bytes=pos,frontend_bytes=len(front),crop=[crop_x,0,crop_w,crop_h],width=160,height=128)
meta['display_box']=[26,24,106,80]
meta.update(queue_frames=queue_frames,queue_base=queue_base)
(O/'commercial.json').write_text(json.dumps(meta,indent=2));print(json.dumps(meta,indent=2))

# Also retain a normal MP4 for reviewing the cut, without altering the source.
trimmed=C/'commercial-trimmed.mp4';stamp=C/'trim-source.sha256'
if not trimmed.exists() or not stamp.exists() or stamp.read_text()!=meta['source_sha256']:
 subprocess.run(['ffmpeg','-v','error','-i',str(source),'-t',str(end),'-c:a','aac','-b:a','128k','-c:v','libx264','-preset','fast','-crf','18','-movflags','+faststart','-y',str(trimmed)],check=True)
 stamp.write_text(meta['source_sha256'])
