#!/usr/bin/env python3
"""Capture the original sixteen VS arenas through a real emulated link cable.

Requires a user supplied DX ROM and the official TGB Dual libretro shared
library. ROM/core/save states stay in ignored build/. No network service is used.
The two linked Game Boys receive independent controller input.
"""
import ctypes as C
from pathlib import Path
from PIL import Image
import argparse
p=argparse.ArgumentParser();p.add_argument('--core',type=Path,default=Path('build/research/tgbdual/tgbdual_libretro.dll'));p.add_argument('--rom',type=Path,default=Path('build/research/mole_mania_dx.gbc'));p.add_argument('--output',type=Path,default=Path('build/vs-reference'));args=p.parse_args()
D=args.core.parent;lib=C.CDLL(str(args.core.resolve()))
class Var(C.Structure):_fields_=[('key',C.c_char_p),('value',C.c_char_p)]
class Game(C.Structure):_fields_=[('path',C.c_char_p),('data',C.c_void_p),('size',C.c_size_t),('meta',C.c_char_p)]
ENV=C.CFUNCTYPE(C.c_bool,C.c_uint,C.c_void_p);VID=C.CFUNCTYPE(None,C.c_void_p,C.c_uint,C.c_uint,C.c_size_t);AUD=C.CFUNCTYPE(C.c_size_t,C.c_void_p,C.c_size_t);POLL=C.CFUNCTYPE(None);INPUT=C.CFUNCTYPE(C.c_int16,C.c_uint,C.c_uint,C.c_uint,C.c_uint)
opts={b'tgbdual_gblink_enable':b'enabled',b'tgbdual_screen_placement':b'left-right',b'tgbdual_switch_screens':b'normal',b'tgbdual_single_screen_mp':b'both players',b'tgbdual_audio_output':b'Game Boy #1'}
pads=[0,0];frame=None;fmt=0
@ENV
def env(cmd,p):
 global fmt
 if cmd==15:
  v=C.cast(p,C.POINTER(Var)).contents;v.value=opts.get(v.key);return bool(v.value)
 if cmd==17:C.cast(p,C.POINTER(C.c_bool))[0]=False;return True
 if cmd==10:fmt=C.cast(p,C.POINTER(C.c_int))[0];return True
 return cmd in (8,16,18,34,37)
@VID
def video(data,w,h,pitch):
 global frame
 if data and data!=C.c_void_p(-1).value:frame=(C.string_at(data,pitch*h),w,h,pitch)
@AUD
def audio(p,n):return n
@POLL
def poll():pass
@INPUT
def inp(port,device,index,id):return int(bool(pads[port]&(1<<id))) if port<2 else 0
for name,cb in [('environment',env),('video_refresh',video),('audio_sample_batch',audio),('input_poll',poll),('input_state',inp)]:getattr(lib,'retro_set_'+name)(cb)
lib.retro_init();raw=args.rom.read_bytes();buf=C.create_string_buffer(raw);game=Game(b'MoleMania.gbc',C.cast(buf,C.c_void_p),len(raw),None);lib.retro_load_game.argtypes=[C.POINTER(Game)];lib.retro_load_game.restype=C.c_bool;assert lib.retro_load_game(C.byref(game))
lib.retro_get_memory_size.argtypes=[C.c_uint];lib.retro_get_memory_size.restype=C.c_size_t;lib.retro_get_memory_data.argtypes=[C.c_uint];lib.retro_get_memory_data.restype=C.c_void_p
lib.retro_serialize_size.restype=C.c_size_t;lib.retro_serialize.argtypes=[C.c_void_p,C.c_size_t];lib.retro_serialize.restype=C.c_bool
out=args.output;out.mkdir(exist_ok=True)
def run(n,p0=0,p1=0):
 pads[:]=[p0,p1]
 for _ in range(n):lib.retro_run()
 pads[:]=[0,0]
def snap(name):
 data,w,h,pitch=frame;print(name,w,h,fmt,flush=True)
 if fmt==2:
  vals=C.cast(C.c_char_p(data),C.POINTER(C.c_uint16));rgb=bytes(v for y in range(h) for x in range(w) for px in [vals[y*pitch//2+x]] for v in [((px>>11)&31)*255//31,((px>>5)&63)*255//63,(px&31)*255//31]);im=Image.frombytes('RGB',(w,h),rgb)
 else:im=Image.frombytes('RGB',(w,h),data,'raw','BGR;15',pitch)
 im.resize((w*3,h*3)).save(out/(name+'.png'))
 for id,label in [(2,'ram'),(3,'vram')]:
  p=lib.retro_get_memory_data(id);n=lib.retro_get_memory_size(id)
  if p and n:(out/(name+'.'+label+'.bin')).write_bytes(C.string_at(p,n))
 n=lib.retro_serialize_size();state=C.create_string_buffer(n);assert lib.retro_serialize(state,n);(out/(name+'.state')).write_bytes(state.raw)

lib.retro_unserialize.argtypes=[C.c_void_p,C.c_size_t];lib.retro_unserialize.restype=C.c_bool
run(240);run(3,8,8);run(240);run(8,32,0);run(90);run(3,256,0);run(180)
n=lib.retro_serialize_size();selection=C.create_string_buffer(n);assert lib.retro_serialize(selection,n)
for stage in range(16):
 assert lib.retro_unserialize(selection,n)
 for _ in range(stage//4):run(3,32,0);run(20)
 for _ in range(stage%4):run(3,128,0);run(20)
 if stage:run(3,256,0);run(90)
 snap(f'stage{stage+1:02d}-select')
 run(3,256,0);run(180)
 if stage==0:snap('skill')
 run(3,8,8);run(240);run(600);run(5,8,8);run(120);run(5,256,256);run(120)
 snap(f'stage{stage+1:02d}')
raw=(out/'stage01.state').read_bytes();state=C.create_string_buffer(raw)
for role in range(2):
 for name,key in [('up',16),('down',32),('left',64),('right',128),('a',256),('b',1)]:
  assert lib.retro_unserialize(state,len(raw));run(2)
  for tick in range(1,101):
   run(1,key if role==0 else 0,key if role==1 else 0)
   if tick in (1,4,8,12,16,24,32,48,64,96):snap(f'pose{role}-{name}-{tick:02d}')
assert lib.retro_unserialize(state,len(raw))
for tick in range(0,3000,30):
 run(30)
 n=lib.retro_serialize_size();st=C.create_string_buffer(n);assert lib.retro_serialize(st,n)
 o=st.raw[n//2+57584:n//2+57600]
 if any(1<=o[i+1]<168 and 1<=o[i]<160 for i in range(0,16,4)):snap('maggie');break
else:raise RuntimeError('Maggie did not appear in the linked reference')
raw=(out/'stage01.state').read_bytes();assert lib.retro_unserialize(C.create_string_buffer(raw),len(raw))
for f in range(201):
 run(1,0,1 if f<5 else 0)
 if f in (17,21,25,29):snap(f'vs_hoe_rotation{(f-17)//4}')
 if f==200:snap('vs_hoe_dropped')
raw=(out/'stage02.state').read_bytes();assert lib.retro_unserialize(C.create_string_buffer(raw),len(raw))
for f in range(555):
 run(1,0,1 if f<5 else 0)
 if f==298:snap('vs_regrow_bud')
 if f==554:snap('vs_regrow_sprout')
lib.retro_unload_game();lib.retro_deinit()
