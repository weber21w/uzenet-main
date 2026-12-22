"""Capture a supplied SNES reference through a separately supplied libretro core.
Analysis only: never changes shipping Joust assets or ROM. Core is not bundled.
"""
import argparse,ctypes as C,json,array,sys
from pathlib import Path
from PIL import Image
class Game(C.Structure):
 _fields_=[('path',C.c_char_p),('data',C.c_void_p),('size',C.c_size_t),('meta',C.c_char_p)]
class Frontend:
 def __init__(self,core,rom):
  self.core=C.CDLL(str(core));self.format=0;self.frame=None;self.buttons=set();self.keep=[]
  def callback(name,signature,fn):
   v=signature(fn);self.keep.append(v);getattr(self.core,name)(v)
  def env(cmd,data):
   if cmd==10:self.format=C.cast(data,C.POINTER(C.c_int))[0];return True
   if cmd==3:C.cast(data,C.POINTER(C.c_bool))[0]=True;return True
   if cmd in (9,31):
    self.directory=b'/tmp/joust-snes';C.cast(data,C.POINTER(C.c_char_p))[0]=self.directory;return True
   if cmd in (17,49):C.cast(data,C.POINTER(C.c_bool))[0]=False;return True
   if cmd==52:C.cast(data,C.POINTER(C.c_uint))[0]=0;return True
   if cmd==47:C.cast(data,C.POINTER(C.c_uint))[0]=3;return True
   return cmd in (11,16,18,32,35,36,37)
  def video(data,w,h,pitch):
   if data:self.frame=(C.string_at(data,pitch*h),w,h,pitch,self.format)
  callback('retro_set_environment',C.CFUNCTYPE(C.c_bool,C.c_uint,C.c_void_p),env)
  callback('retro_set_video_refresh',C.CFUNCTYPE(None,C.c_void_p,C.c_uint,C.c_uint,C.c_size_t),video)
  callback('retro_set_audio_sample',C.CFUNCTYPE(None,C.c_int16,C.c_int16),lambda a,b:None)
  callback('retro_set_audio_sample_batch',C.CFUNCTYPE(C.c_size_t,C.c_void_p,C.c_size_t),lambda data,n:n)
  callback('retro_set_input_poll',C.CFUNCTYPE(None),lambda:None)
  callback('retro_set_input_state',C.CFUNCTYPE(C.c_int16,C.c_uint,C.c_uint,C.c_uint,C.c_uint),lambda port,device,index,button:int(port==0 and device==1 and button in self.buttons))
  self.core.retro_init();payload=rom.read_bytes();self.rom=C.create_string_buffer(payload)
  self.core.retro_load_game.argtypes=[C.POINTER(Game)];self.core.retro_load_game.restype=C.c_bool
  assert self.core.retro_load_game(C.byref(Game(str(rom).encode(),C.cast(self.rom,C.c_void_p),len(payload),None)))
  self.core.retro_serialize_size.restype=C.c_size_t
  self.core.retro_serialize.argtypes=[C.c_void_p,C.c_size_t];self.core.retro_serialize.restype=C.c_bool
  self.core.retro_get_memory_data.argtypes=[C.c_uint];self.core.retro_get_memory_data.restype=C.c_void_p
  self.core.retro_get_memory_size.argtypes=[C.c_uint];self.core.retro_get_memory_size.restype=C.c_size_t
 def load(self,state):
  self.core.retro_unserialize.argtypes=[C.c_void_p,C.c_size_t];self.core.retro_unserialize.restype=C.c_bool
  payload=state.read_bytes();data=C.create_string_buffer(payload);assert self.core.retro_unserialize(data,len(payload))
 def run(self,n,buttons):
  self.buttons=set(buttons)
  for _ in range(n):self.core.retro_run()
 def save(self,out,name):
  data,w,h,pitch,fmt=self.frame;rgb=bytearray()
  for y in range(h):
   for x in range(w):
    if fmt==1:
     at=y*pitch+x*4;rgb.extend((data[at+2],data[at+1],data[at]))
    else:
     at=y*pitch+x*2;v=int.from_bytes(data[at:at+2],'little')
     rgb.extend((((v>>11)&31)*255//31,((v>>5)&63)*255//63,(v&31)*255//31) if fmt==2 else (((v>>10)&31)*255//31,((v>>5)&31)*255//31,(v&31)*255//31))
  Image.frombytes('RGB',(w,h),bytes(rgb)).save(out/(name+'.png'))
  size=self.core.retro_serialize_size();state=C.create_string_buffer(size);assert self.core.retro_serialize(state,size)
  (out/(name+'.state')).write_bytes(state.raw)
  memories={}
  for i in (0,2,3):
   size=self.core.retro_get_memory_size(i);pointer=self.core.retro_get_memory_data(i);memories[i]=size
   if size and pointer:(out/(name+f'.memory{i}')).write_bytes(C.string_at(pointer,size))
  return dict(name=name,width=w,height=h,pixel_format=fmt,state_bytes=len(state),memories=memories)
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('core',type=Path);p.add_argument('rom',type=Path);p.add_argument('--out',type=Path,required=True);p.add_argument('--actions',type=json.loads,required=True);a=p.parse_args();a.out.mkdir(parents=True,exist_ok=True)
 f=Frontend(a.core,a.rom);report=[]
 for event in a.actions:
  f.run(event['frames'],event.get('buttons',[]))
  if 'name' in event:report.append(f.save(a.out,event['name']))
 (a.out/'capture.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
