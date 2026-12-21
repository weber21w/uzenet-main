"""Sector-aligned uncompressed baseline: 15 fps, 160x118x4, streamed ADPCM4.
Each 20-sector packet contains a 32-byte header (palette first), 506 audio
bytes, six padding bytes, 9440 image bytes, and 256 trailing padding bytes.
"""
import json,struct,hashlib,subprocess
from pathlib import Path
import numpy as np
from PIL import Image
from game_resources import image as resource_image,output_dir,movie_dir
from shared_palette import rgb
from audio_encode4 import encode4_continuous
R=Path(__file__).resolve().parents[1];O=movie_dir();O.mkdir(parents=True,exist_ok=True)
OLD=output_dir()
audio=bytearray();segments=[]
raw=subprocess.check_output(['ffmpeg','-v','error','-i',str(R/'assets/music/flac/S150.flac'),'-ac','1','-ar','15180','-f','u8','-'])
raw=raw[:3060*253];raw+=bytes([128])*max(0,3060*253-len(raw))
from export_intro import announcement
announcement()
raw+=subprocess.check_output(['ffmpeg','-v','error','-i',str(announcement()),'-ac','1','-ar','15180','-f','u8','-'])
raw=raw[:3420*253]+bytes([128])*max(0,3420*253-len(raw))
raw=raw[:len(raw)//8*8]
for start in range(0,len(raw),240000):
 cache=O/f'audio-{start}-{hashlib.sha256(raw[start:start+240000]).hexdigest()[:12]}.ad4'
 if not cache.exists():cache.write_bytes(encode4_continuous(raw[start:start+240000]))
 data=cache.read_bytes();segments.append((0x280000+len(audio),len(data)//4));audio.extend(data)
directory=b''.join(struct.pack('<IH',*s) for s in segments)+bytes([0,len(segments),255])
(O/'audio_assets.h').write_text(f'#define AUDIO_SEGMENT_COUNT {len(segments)}\n#define AUDIO_SFX_COUNT 0\n#define AUDIO_DESCRIPTOR_OFFSET 0UL\n')
(O/'archive_assets.h').write_text('#define AUDIO_DIRECTORY_SLOT 0x3cf000UL\n')
(O/'fmv_assets.h').write_text(f'#define FMV_FRAMES 855\n#define FMV_SECTORS 20\n#define FMV_FRAME_BYTES 10240UL\n#define FMV_AUDIO_BYTES 506\n#define FMV_DIRECTORY_BYTES {len(directory)}\n#define FMV_FIRST_SECTOR 122UL\n')
# UZE dependency starts at sector 121; reserve one sector for the directory.
blob=bytearray(directory.ljust(512,b'\0'));crgb=rgb(np.arange(256))
captures=[]
# Reuse the exact opaque runtime banner (SINGLE MED selected), including its
# fixed palette indices. Keep the backing title page blank for later choices.
meta=json.loads((OLD/'assets.json').read_text())
with (OLD/'WALK.DAT').open('rb') as f:
 f.seek(meta['ui_disk_offset']+8*1152);menu=np.frombuffer(f.read(1152),dtype=np.uint8).reshape(24,48)
default_menu=np.empty((24,96),dtype=np.uint8)
default_menu[:,::2]=menu>>4;default_menu[:,1::2]=menu&15
for i in range(855):
 tick=864+round((i*4)*2736/3060/4)*4 if i<765 else 3600+(i-765)*4
 im=resource_image(f'intro/movie-{tick}.png').convert('RGB').resize((160,118),Image.Resampling.LANCZOS)
 # A cheap per-frame palette search in the hardware DAC's color space.
 a=np.asarray(im).astype(np.int32);dac=(np.rint(a[:,:,0]*7/255).astype(np.uint16)|np.rint(a[:,:,1]*7/255).astype(np.uint16)<<3|np.rint(a[:,:,2]*3/255).astype(np.uint16)<<6)
 hist=np.bincount(dac.ravel(),minlength=256).astype(np.float64);d=((crgb[:,None,:]-crgb[None,:,:])**2).sum(axis=2)
 chosen=[0,255];best=d[:,chosen].min(axis=1)
 while len(chosen)<16:
  cost=(np.minimum(best[:,None],d)*hist[:,None]).sum(axis=0);cost[chosen]=np.inf
  chosen.append(int(cost.argmin()));best=np.minimum(best,d[:,chosen[-1]])
 if i>=765:
  from frontend_palette import indexer
  chosen=json.loads((OLD/'frontend-palettes.json').read_text())['title']
  if tick>=3696:im.paste((0,0,0),(0,86,160,118))
  p=indexer(chosen)(im)
  if i==854:p[86:110,32:128]=default_menu
 else:
  lookup=d[:,chosen].argmin(axis=1).astype(np.uint8);p=lookup[dac]
 header=bytes(chosen)+struct.pack('<HH',i,tick)+bytes(12)
 sound=bytes(audio[i*506:(i+1)*506]).ljust(506,b'\0')
 packet=header+sound+bytes(6)+((p[:,::2]<<4)|p[:,1::2]).tobytes()+bytes(256)
 assert len(packet)==10240;blob.extend(packet);captures.append(tick)
 if i%100==0:print('FMV frame',i,flush=True)
(O/'FMV.DAT').write_bytes(blob)
(O/'fmv.json').write_text(json.dumps(dict(frames=855,fps=15,width=160,height=118,packet_bytes=10240,video_bytes_per_frame=9440,audio_bytes_per_frame=506,directory_bytes=len(directory),audio_bytes=len(audio),source_frames=captures,format='raw4-interleaved-adpcm4',bytes=len(blob)),indent=2))
