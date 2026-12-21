"""Private linked-Game-Boy reference harness; requires a user-supplied ROM/core.
No cartridge/core/state is distributed. TGB Dual serialization is checked before
reading audio observations. Callback objects and ROM storage stay alive.
"""
import ctypes as C
from pathlib import Path
APU_OFFSET=59814
class Apu(C.Structure):
 _fields_=[('sq1_playing',C.c_bool)]+[(n,C.c_int32) for n in
 ['sq1_sw_time','sq1_sw_dir','sq1_sw_shift','sq1_len','sq1_init_len','sq1_type','sq1_vol','sq1_init_vol','sq1_env_dir','sq1_env_speed','sq1_freq','sq1_init_freq','sq1_hold']]+[('sq2_playing',C.c_bool)]+[(n,C.c_int32) for n in
 ['sq2_len','sq2_init_len','sq2_type','sq2_vol','sq2_init_vol','sq2_env_dir','sq2_env_speed','sq2_freq','sq2_init_freq','sq2_hold']]+[('wav_playing',C.c_bool)]+[(n,C.c_int32) for n in
 ['wav_vol','wav_freq','wav_init_freq','wav_init_len','wav_len','wav_hold']]+[('noi_playing',C.c_bool)]+[(n,C.c_int32) for n in
 ['noi_len','noi_init_len','noi_vol','noi_init_vol','noi_env_dir','noi_env_speed','noi_freq','noi_init_freq','noi_hold','noi_step','master_enable']]+[('ch_enable',C.c_int32*8),('master_vol',C.c_int32*2),('ch_on',C.c_int32*4),('wav_enable',C.c_int32)]
assert C.sizeof(Apu)==236
class Var(C.Structure):_fields_=[('key',C.c_char_p),('value',C.c_char_p)]
class Game(C.Structure):_fields_=[('path',C.c_char_p),('data',C.c_void_p),('size',C.c_size_t),('meta',C.c_char_p)]
class LinkedReference:
 def __init__(self,core='build/research/tgbdual/tgbdual_libretro.dll',rom='build/research/mole_mania_dx.gbc'):
  self.lib=C.CDLL(str(Path(core).resolve()));self.pads=[0,0];self.frame=None;self.pcm=bytearray();self.record=False
  opts={b'tgbdual_gblink_enable':b'enabled',b'tgbdual_screen_placement':b'left-right',b'tgbdual_switch_screens':b'normal',b'tgbdual_single_screen_mp':b'both players',b'tgbdual_audio_output':b'Game Boy #1'}
  def env(cmd,p):
   if cmd==15:
    v=C.cast(p,C.POINTER(Var)).contents;v.value=opts.get(v.key);return bool(v.value)
   if cmd==17:C.cast(p,C.POINTER(C.c_bool))[0]=False;return True
   if cmd==10:self.fmt=C.cast(p,C.POINTER(C.c_int))[0];return True
   return cmd in (8,16,18,34,37)
  def video(data,w,h,pitch):
   if data and data!=C.c_void_p(-1).value:self.frame=(C.string_at(data,pitch*h),w,h,pitch)
  def audio(p,n):
   if self.record:self.pcm.extend(C.string_at(p,n*4))
   return n
  def inp(port,device,index,key):return int(port<2 and bool(self.pads[port]&(1<<key)))
  types=[C.CFUNCTYPE(C.c_bool,C.c_uint,C.c_void_p),C.CFUNCTYPE(None,C.c_void_p,C.c_uint,C.c_uint,C.c_size_t),C.CFUNCTYPE(C.c_size_t,C.c_void_p,C.c_size_t),C.CFUNCTYPE(None),C.CFUNCTYPE(C.c_int16,C.c_uint,C.c_uint,C.c_uint,C.c_uint)]
  self.callbacks=[t(f) for t,f in zip(types,[env,video,audio,lambda:None,inp])]
  for name,cb in zip(['environment','video_refresh','audio_sample_batch','input_poll','input_state'],self.callbacks):getattr(self.lib,'retro_set_'+name)(cb)
  self.lib.retro_init();raw=Path(rom).read_bytes();self.rom=C.create_string_buffer(raw);g=Game(b'MoleMania.gbc',C.cast(self.rom,C.c_void_p),len(raw),None)
  self.lib.retro_load_game.argtypes=[C.POINTER(Game)];self.lib.retro_load_game.restype=C.c_bool;assert self.lib.retro_load_game(C.byref(g))
  self.lib.retro_serialize_size.restype=C.c_size_t
  for n in ['serialize','unserialize']:
   f=getattr(self.lib,'retro_'+n);f.argtypes=[C.c_void_p,C.c_size_t];f.restype=C.c_bool
  self.size=self.lib.retro_serialize_size();self.buffer=C.create_string_buffer(self.size)
 def state(self):
  assert self.lib.retro_serialize(self.buffer,self.size);return self.buffer.raw
 def restore(self,state):
  if isinstance(state,(str,Path)):state=Path(state).read_bytes()
  else:state=bytes(state)
  assert len(state)==self.size and self.lib.retro_unserialize(C.create_string_buffer(state),len(state));self.pads[:]=[0,0]
 def run(self,n=1,p0=0,p1=0):
  self.pads[:]=[p0,p1]
  for _ in range(n):self.lib.retro_run()
  self.pads[:]=[0,0]
 def image(self,path):
  from PIL import Image
  data,w,h,pitch=self.frame;assert self.fmt==2
  vals=C.cast(C.c_char_p(data),C.POINTER(C.c_uint16))
  rgb=bytes(v for y in range(h) for x in range(w) for px in [vals[y*pitch//2+x]] for v in [((px>>11)&31)*255//31,((px>>5)&63)*255//63,(px&31)*255//31])
  Image.frombytes('RGB',(w,h),rgb).resize((w*3,h*3)).save(path)
 def close(self):self.lib.retro_unload_game();self.lib.retro_deinit()
 def __enter__(self):return self
 def __exit__(self,*args):self.close()

def observation(state,seat=0):
 b=state[seat*len(state)//2:(seat+1)*len(state)//2]
 live=Apu.from_buffer_copy(b,APU_OFFSET);a=Apu.from_buffer_copy(b,APU_OFFSET+C.sizeof(Apu));mem=b[APU_OFFSET+C.sizeof(Apu)*2:APU_OFFSET+C.sizeof(Apu)*2+256]
 assert live.master_enable in (0,1) and a.master_enable in (0,1)
 assert 0<=a.sq1_freq<2048 and 0<=a.sq2_freq<2048 and 0<=a.wav_freq<2048
 assert all(0<=v<16 for v in [a.sq1_vol,a.sq2_vol,a.noi_vol])
 sample={'pulse1':dict(active=bool(a.sq1_playing),frequency=a.sq1_freq,volume=a.sq1_vol,duty=a.sq1_type,sweep=mem[0]),
 'pulse2':dict(active=bool(a.sq2_playing),frequency=a.sq2_freq,volume=a.sq2_vol,duty=a.sq2_type),
 'wave':dict(active=bool(a.wav_playing and a.wav_enable),frequency=a.wav_freq,volumeCode=(mem[12]>>5)&3,patternType=0),
 'noise':dict(active=bool(a.noi_playing),volume=a.noi_vol,polynomial=mem[18],shortLfsr=bool(mem[18]&8))}
 return sample,mem,live
