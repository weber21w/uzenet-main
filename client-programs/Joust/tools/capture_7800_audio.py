"""Capture isolated sound IDs from the user's original ROM in ProSystem.

No waveform reconstruction or guessed recording aliases: the ROM executes its
own ServiceSFX. GameActiveFlag blocks new gameplay sound requests, while the
game-over timer is held to prevent returning to the attract screen.
"""
import argparse,array,ctypes as C,hashlib,json,re,wave
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--core',type=Path,required=True)
 p.add_argument('--out',type=Path,default=ROOT/'default/rom-audio')
 a=p.parse_args();a.out.mkdir(parents=True,exist_ok=True)
 lib=C.CDLL(str(a.core.resolve()));buttons=0;pcm=array.array('h')
 ENV=C.CFUNCTYPE(C.c_bool,C.c_uint,C.c_void_p)
 VID=C.CFUNCTYPE(None,C.c_void_p,C.c_uint,C.c_uint,C.c_size_t)
 AUDIO=C.CFUNCTYPE(None,C.c_int16,C.c_int16)
 BATCH=C.CFUNCTYPE(C.c_size_t,C.POINTER(C.c_int16),C.c_size_t)
 POLL=C.CFUNCTYPE(None);INPUT=C.CFUNCTYPE(C.c_int16,C.c_uint,C.c_uint,C.c_uint,C.c_uint)
 system=str(a.out.resolve()).encode()
 @ENV
 def env(cmd,data):
  if cmd in (9,31):C.cast(data,C.POINTER(C.c_char_p))[0]=system;return True
  return cmd in (10,11,16,18,35)
 @VID
 def video(*unused):pass
 @AUDIO
 def audio(l,r):pcm.append((l+r)//2)
 @BATCH
 def batch(data,frames):
  pcm.extend((int(data[i*2])+int(data[i*2+1]))//2 for i in range(frames));return frames
 @POLL
 def poll():pass
 @INPUT
 def inp(port,device,index,button):return int(port==0 and bool(buttons&(1<<button)))
 for name,cb in [('environment',env),('video_refresh',video),('audio_sample',audio),('audio_sample_batch',batch),('input_poll',poll),('input_state',inp)]:getattr(lib,'retro_set_'+name)(cb)
 lib.retro_init()
 class Info(C.Structure):_fields_=[('path',C.c_char_p),('data',C.c_void_p),('size',C.c_size_t),('meta',C.c_char_p)]
 class Geometry(C.Structure):_fields_=[('w',C.c_uint),('h',C.c_uint),('mw',C.c_uint),('mh',C.c_uint),('aspect',C.c_float)]
 class Timing(C.Structure):_fields_=[('fps',C.c_double),('sample_rate',C.c_double)]
 class AV(C.Structure):_fields_=[('geometry',Geometry),('timing',Timing)]
 rom=(ROOT/'assets/Joust (USA).bin').read_bytes();blob=C.create_string_buffer(rom)
 info=Info(b'Joust.bin',C.cast(blob,C.c_void_p),len(rom),None)
 lib.retro_load_game.argtypes=[C.POINTER(Info)];lib.retro_load_game.restype=C.c_bool
 assert lib.retro_load_game(C.byref(info))
 av=AV();lib.retro_get_system_av_info(C.byref(av));rate=round(av.timing.sample_rate)
 lib.retro_get_memory_data.restype=C.c_void_p
 mem=(C.c_uint8*65536).from_address(lib.retro_get_memory_data(2))
 for frame in range(200):
  buttons=(1<<3) if 30<=frame<35 else (1<<0) if 90<=frame<100 else 0;lib.retro_run()
 buttons=0
 lib.retro_serialize_size.restype=C.c_size_t;size=lib.retro_serialize_size();state=C.create_string_buffer(size)
 lib.retro_serialize.argtypes=[C.c_void_p,C.c_size_t];lib.retro_serialize.restype=C.c_bool
 lib.retro_unserialize.argtypes=[C.c_void_p,C.c_size_t];lib.retro_unserialize.restype=C.c_bool
 # Instrument only the gameplay stop hook. Otherwise idle players cancel skid
 # before its first slice. The sound driver, tables and TIA remain untouched.
 signature=bytes.fromhex('c5 6b d0 09 a9 00 85 19 a9 ff 85 6b 60')
 memory=bytes(mem);silence=[i for i in range(0x8000,65536) if memory.startswith(signature,i)]
 assert silence and len(silence)<=2,silence
 for address in silence:mem[address]=0x60
 assert lib.retro_serialize(state,size)
 names={int(v,16):n for n,v in re.findall(r'#define SFX_(\w+) (0x[\dA-F]+)u',(ROOT/'include/joust7800_consts.h').read_text()) if int(v,16)<19}
 report={'rom_sha256':hashlib.sha256(rom).hexdigest(),'core_sha256':hashlib.sha256(a.core.read_bytes()).hexdigest(),'instrumentation':{'SilenceSFXIfPlaying_RTS':list(map(hex,silence))},'fps':av.timing.fps,'sample_rate':rate,'effects':[]}
 for effect in range(19):
  assert lib.retro_unserialize(state,size)
  # Flush prior sounds through the real ROM's end-marker path.
  # ServiceSFX increments the cursor before reading: index 9 reaches FF at 10.
  mem[0x6b]=mem[0x6c]=18;mem[0x2100]=mem[0x2101]=1;mem[0x2102]=mem[0x2103]=9
  for _ in range(4):
   pcm=array.array('h');mem[0x4b]=0;mem[0x95]=1;mem[0x90]=127;lib.retro_run()
  assert mem[0x6b]==mem[0x6c]==255
  assert max(map(abs,pcm))<=1,('Previous sound leaked into capture',effect)
  pcm=array.array('h');mem[0x6b]=effect|128;mem[0x6c]=255;trace=[]
  for frame in range(300):
   mem[0x4b]=0;mem[0x95]=1;mem[0x90]=127
   lib.retro_run();trace.append([mem[0x6b],mem[0x2100],mem[0x2102]])
   assert mem[0x6c]==255,('Unexpected second voice',effect,frame,mem[0x6c])
   if mem[0x6b]==255:break
  assert any(pcm),('Silent original effect',effect)
  path=a.out/f'{effect:02x}-{names[effect]}.wav'
  with wave.open(str(path),'wb') as w:w.setparams((1,2,rate,len(pcm),'NONE','not compressed'));w.writeframes(pcm.tobytes())
  row=dict(id=effect,name=names[effect],file=path.name,frames=len(trace),ended=trace[-1][0]==255,sha256=hashlib.sha256(path.read_bytes()).hexdigest(),trace=trace)
  report['effects'].append(row);print(effect,names[effect],len(trace),row['ended'],flush=True)
 (a.out/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
 lib.retro_unload_game();lib.retro_deinit()

if __name__=='__main__':main()
