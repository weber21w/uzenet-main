"""Capture the user's ROM with a separately built ProSystem libretro core."""
import ctypes as C,argparse,json,re
from pathlib import Path
from PIL import Image
p=argparse.ArgumentParser();p.add_argument('--core',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--title',action='store_true');p.add_argument('--dynamic-check',action='store_true');p.add_argument('--lava-check',action='store_true');args=p.parse_args();args.out.mkdir(parents=True,exist_ok=True)
lib=C.CDLL(str(args.core.resolve()));buttons=0;latest=None
ENV=C.CFUNCTYPE(C.c_bool,C.c_uint,C.c_void_p);VID=C.CFUNCTYPE(None,C.c_void_p,C.c_uint,C.c_uint,C.c_size_t);AUDIO=C.CFUNCTYPE(None,C.c_int16,C.c_int16);BATCH=C.CFUNCTYPE(C.c_size_t,C.c_void_p,C.c_size_t);POLL=C.CFUNCTYPE(None);INPUT=C.CFUNCTYPE(C.c_int16,C.c_uint,C.c_uint,C.c_uint,C.c_uint)
system_dir=C.c_char_p(b'/tmp')
@ENV
def env(cmd,data):
 if cmd in (9,31):C.cast(data,C.POINTER(C.c_char_p))[0]=system_dir;return True
 return cmd in (10,11,16,18,35)
@VID
def video(data,w,h,pitch):
 global latest
 if data:latest=(C.string_at(data,pitch*h),w,h,pitch)
@AUDIO
def audio(l,r):pass
@BATCH
def batch(data,frames):return frames
@POLL
def poll():pass
@INPUT
def inp(port,device,index,button):return int(port==0 and bool(buttons&(1<<button)))
for name,cb in [('environment',env),('video_refresh',video),('audio_sample',audio),('audio_sample_batch',batch),('input_poll',poll),('input_state',inp)]:getattr(lib,'retro_set_'+name)(cb)
lib.retro_init()
class Info(C.Structure):_fields_=[('path',C.c_char_p),('data',C.c_void_p),('size',C.c_size_t),('meta',C.c_char_p)]
rom=Path(__file__).resolve().parents[1]/'assets/Joust (USA).bin';blob=rom.read_bytes();data=C.create_string_buffer(blob);info=Info(str(rom).encode(),C.cast(data,C.c_void_p),len(blob),None)
lib.retro_load_game.argtypes=[C.POINTER(Info)];lib.retro_load_game.restype=C.c_bool
assert lib.retro_load_game(C.byref(info))
lib.retro_get_memory_data.restype=C.c_void_p;mem=lib.retro_get_memory_data(2)
for frame in range(201 if args.dynamic_check or args.lava_check else 1801):
 buttons=0 if args.title else (1<<3) if 30<=frame<35 else (1<<0) if 90<=frame<100 else 0
 lib.retro_run()
 if frame in (200,600,1200,1800):
  b,w,h,pitch=latest;pixels=[]
  for y in range(h):
   for x in range(w):
    v=int.from_bytes(b[y*pitch+x*2:y*pitch+x*2+2],'little');pixels.append((((v>>11)&31)*255//31,((v>>5)&63)*255//63,(v&31)*255//31))
  image=Image.new('RGB',(w,h));image.putdata(pixels);image.resize((w*2,h*2),Image.NEAREST).save(args.out/f'frame-{frame}.png')
  ram=C.string_at(mem,65536);(args.out/f'frame-{frame}.ram').write_bytes(ram);print(frame,w,h,list(ram[0x190:0x1a8]))
if args.dynamic_check:
 from joust_rom_graphics import blank,paint,atari_color,NTSC,asm_table
 baseline=C.string_at(mem,65536);root=Path(__file__).resolve().parents[1]
 labels={n:int(v,16) for n,v in re.findall(r'#define (\w+) (0x[\dA-F]+)u',(root/'include/joust7800_ram.h').read_text())}
 pads=((14,0x1F60),(9,0x1C8A),(5,0x1C34),(3,0x1A71));checked=errors=0
 samples=[(x,y) for y in range(160,168) for x in (*range(32),*range(128,160))]
 samples += [(x,y) for left,top in ((56,160),(0,96),(120,88),(56,48)) for y in range(top,top+8) for x in range(left,left+24)]
 for step in range(31):
  state=bytearray(baseline)
  for n,count in (('GameObjectState',25),('EggStateBase',12),('ESRoutineIndex',24)):
   state[labels[n]:labels[n]+count]=bytes(count)
  for n in ('TrollState','P0DeathState','P1DeathState'):state[labels[n]]=0
  for a in (0x1F4F,0x1F53,0x1FA5,0x1FA9):state[a]=160
  state[0x1F5B]=(253+step)&255;state[0x1F57]=130-step
  for p,(obj,a) in enumerate(pads):
   lo,pw=((0xBA,0x5C),(0xB6,0x7C),(0xBA,0x7C),(0xBA,0x9C))[(step+p)%4]
   state[a]=lo;state[a+1]=pw
  C.memmove(mem,bytes(state),65536);buttons=0;lib.retro_run();lib.retro_run()
  state=C.string_at(mem,65536)
  overrides={11:(0,0x18,state[0x1F5B]),12:(0,0x18,state[0x1F57])}
  overrides.update({obj:(state[a],state[a+1],asm_table('BackgroundSpriteXCoordLUT',33)[obj]) for obj,a in pads})
  expected=paint(blank(),range(33),overrides=overrides)
  b,w,h,pitch=latest;cache={};inks=set(state[0x190:0x1A8])|{0}
  for x,y in samples:
   value=int.from_bytes(b[(y+16)*pitch+x*4:(y+16)*pitch+x*4+2],'little')
   if value not in cache:
    rgb=(((value>>11)&31)*255//31,((value>>5)&63)*255//63,(value&31)*255//31)
    cache[value]=atari_color(min(inks,key=lambda c:sum((a-b)**2 for a,b in zip(rgb,NTSC[c]))))
   if cache[value]!=(expected[y][x] or 0):
    if errors<8:print('dynamic mismatch',step,x,y,cache[value],expected[y][x])
    errors+=1
   checked+=1
 report=dict(cases=31,checked_pixels=checked,mismatches=errors,reference='ProSystem running the original ROM',hardware_tested=False)
 (args.out/'dynamic-scenery-check.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
 if errors:raise SystemExit(1)
if args.lava_check:
 from joust_rom_graphics import blank,paint,atari_color,NTSC,asm_table
 baseline=C.string_at(mem,65536);root=Path(__file__).resolve().parents[1]
 labels={n:int(v,16) for n,v in re.findall(r'#define (\w+) (0x[\dA-F]+)u',(root/'include/joust7800_ram.h').read_text())}
 levels=((28,0x1FD9),(29,0x1FDD),(23,0x1FC3),(24,0x1FC7),(17,0x1FB0),(18,0x1FAC))
 checked=errors=0
 for zone in range(2):
  for height in range(1,9):
   state=bytearray(baseline)
   for name,count in (('GameObjectState',25),('EggStateBase',12),('ESRoutineIndex',24)):
    state[labels[name]:labels[name]+count]=bytes(count)
   state[labels['TrollState']]=0
   for _,a in levels:state[a]=0xAF;state[a+1]=160
   for side in range(2):
    a=levels[2+2*zone+side][1];state[a]=0xB0-height;state[a+1]=124 if side else 255
   C.memmove(mem,bytes(state),65536);buttons=0;lib.retro_run();lib.retro_run()
   state=C.string_at(mem,65536)
   overrides={obj:(state[a-2],state[a-1],state[a+1],state[a]) for obj,a in levels}
   expected=paint(blank(),range(33),overrides=overrides)
   b,w,h,pitch=latest;cache={};inks=set(state[0x190:0x1A8])|{0}
   for y in range(168,184):
    for x in (*range(32),*range(128,160)):
     value=int.from_bytes(b[(y+16)*pitch+x*4:(y+16)*pitch+x*4+2],'little')
     if value not in cache:
      rgb=(((value>>11)&31)*255//31,((value>>5)&63)*255//63,(value&31)*255//31)
      cache[value]=atari_color(min(inks,key=lambda c:sum((a-b)**2 for a,b in zip(rgb,NTSC[c]))))
     if cache[value]!=(expected[y][x] or 0):
      if errors<8:print('lava mismatch',zone,height,x,y,cache[value],expected[y][x])
      errors+=1
     checked+=1
 report=dict(cases=16,heights=8,visible_lava_zones=2,checked_pixels=checked,mismatches=errors,reference='ProSystem executing the supplied 7800 ROM',hardware_tested=False)
 (args.out/'lava-scenery-check.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
 if errors:raise SystemExit(1)
lib.retro_unload_game();lib.retro_deinit()

