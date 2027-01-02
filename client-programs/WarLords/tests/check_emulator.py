#!/usr/bin/env python3
"""Exercise a real cartridge, controller/mouse packets, complete rounds and sync."""
import argparse,ctypes as C,hashlib,json,os,socket,subprocess,time
from collections import Counter
from pathlib import Path
from PIL import Image
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--arena',choices=('neo','classic'),default='neo');a=p.parse_args()
out=root/f'default/emulator-test-{a.arena}';out.mkdir(exist_ok=True);(out/'results.json').unlink(missing_ok=True);rom=root/'default/WarLords.uze';elf=rom.with_suffix('.elf')
sym={v[-1]:int(v[0],16) for line in subprocess.check_output(['avr-nm',elf],text=True).splitlines() if len(v:=line.split())==3}
class Ball(C.LittleEndianStructure):
 _pack_=1;_fields_=[('x',C.c_uint16),('y',C.c_uint16),('vx',C.c_int16),('vy',C.c_int16),('timer',C.c_uint16),('last',C.c_uint8)]
class Player(C.LittleEndianStructure):
 _pack_=1;_fields_=[(n,C.c_uint8) for n in ('type','position','target','react','hold','ball')]+[('direction',C.c_int8),('aim',C.c_int8)]
class Burst(C.LittleEndianStructure):
 _pack_=1;_fields_=[('tile',C.c_uint16),('life',C.c_uint8)]
class Game(C.LittleEndianStructure):
 _pack_=1;_fields_=[('rng',C.c_uint32),('tick',C.c_uint16),('ready',C.c_uint16),('balls',Ball*4),('players',Player*4),('damage',C.c_uint8*19),('bursts',Burst*4),('wins',C.c_uint8*4)]+[(n,C.c_uint8) for n in ('alive','phase','winner','next_ball','events','next_burst')]
size=int(next(line.split()[1] for line in subprocess.check_output(['avr-nm','-S',elf],text=True).splitlines() if line.split()[-1]=='wl'),16);assert size==C.sizeof(Game)
with socket.socket() as listener:listener.bind(('127.0.0.1',0));port=listener.getsockname()[1]
(out/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nRenderPath=3\nDisplayGameOnly=1\nSystemMessages=0\nFrameMerge=0\nFastFlash=0\n')
log=(out/'emulator.log').open('w');proc=subprocess.Popen([str(a.emulator.resolve()),str(rom)],cwd=out,stdout=log,stderr=log,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'})
sock=None
try:
 for _ in range(100):
  try:sock=socket.create_connection(('127.0.0.1',port),timeout=2);break
  except OSError:
   assert proc.poll() is None,(out/'emulator.log').read_text();time.sleep(.05)
 assert sock;sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);sock.settimeout(30);stream=sock.makefile('rb');json.loads(stream.readline())
 def cmd(text):
  sock.sendall((text+'\n').encode());r=json.loads(stream.readline());assert r.get('ok'),(text,r);return r
 def wait():
  end=time.monotonic()+40
  while not cmd('GET_STATE')['paused']:
   assert time.monotonic()<end,'emulator timeout';time.sleep(.002)
 def frames(n):cmd(f'RUN_FRAMES {n}');wait()
 def read(name,n=1):
  return b''.join(bytes(cmd(f'READ_MEM SRAM {(sym[name]+i)&4095} {min(128,n-i)}')['values']) for i in range(0,n,128))
 def write(name,data,offset=0):cmd(f'WRITE_MEM SRAM {(sym[name]+offset)&4095} '+' '.join(map(str,data)))
 def game():return Game.from_buffer_copy(read('wl',size))
 def press(mask,n=3):cmd(f'SET_INPUT 0 {mask} {n+1}');frames(n);cmd('SET_INPUT 0 0 3');frames(3)
 def packet(port,delta):
  hi=(128 if delta<0 else 0)|min(abs(delta),127);reverse=int(f'{hi:016b}'[::-1],2)
  cmd(f'PACKET_INPUT {port} {0x8000|(reverse<<16)} 32')
 def capture(name):
  info=cmd('SCREENSHOT_CAPTURE');data=bytearray()
  while len(data)<info['size']:data.extend(cmd(f'SCREENSHOT_READ {len(data)} 4096')['values'])
  import io
  with Image.open(io.BytesIO(data)) as im:im.save(out/name)
 def native(name):
  cmd(f'RUN_TO {sym["ProcessSprites"]//2}');wait();cmd(f'RUN_TO {sym["RestoreBackground"]//2}');wait()
  video=read('vram',30*26);ram=read('ram_tiles',32*64);flash=rom.read_bytes()[512:];pixels=bytearray()
  for y in range(208):
   for x in range(240):
    tile=video[(y//8)*30+x//8];at=(y&7)*8+(x&7)
    c=ram[tile*64+at] if tile<32 else flash[sym['field_tiles']+(tile-32)*64+at]
    pixels.extend(((c&7)*255//7,((c>>3)&7)*255//7,((c>>6)&3)*255//3))
  Image.frombytes('RGB',(240,208),bytes(pixels)).resize((720,624),Image.Resampling.NEAREST).save(out/name)
 cmd('LOAD_ROM WAIT '+str(rom));cmd('STACK_PROBE CLEAR');frames(40);capture('title.png')
 if a.arena=='classic':press(32)
 press(8);press(8);assert read('in_match')==b'\0'
 # Give the bottom fort the second controller port through the real menu.
 press(16);press(128);press(128);press(32);assert list(read('seats',4))==[1,3,3,2]
 press(8);assert read('in_match')==b'\1' and game().alive==15
 start=game();cmd('PACKET_INPUT 0 128 16');packet(1,3);frames(8);after=game()
 dt=(after.tick-start.tick)&65535;pad_move=after.players[0].position-start.players[0].position;mouse_move=(after.players[3].position-start.players[3].position)*(1 if a.arena=='classic' else -1)
 assert 0<pad_move<=4*dt and 0<mouse_move<=3*dt,(dt,pad_move,mouse_move)
 cmd('PACKET_INPUT 0 0 16');packet(1,127);frames(3);packet(1,0);frames(3);stopped=game().players[3].position;frames(4);assert game().players[3].position==stopped,'mouse deltas queued'
 capture('mixed-input-signal.png');native('gameplay.png')
 cmd('PACKET_INPUT 0 0 16');cmd('PACKET_INPUT 1 0 16')
 # More removed cells than animation slots must all disappear from VRAM.
 g=game();flash=rom.read_bytes()[512:];changed=[]
 for at in range(26*26):
  if 69<=flash[(sym['wl_classic_map'] if a.arena=='classic' else sym['field_map_new']+2)+at]<85:
   bit=flash[sym['wl_classic_index' if a.arena=='classic' else 'wl_fort_index']+at];assert bit<152;g.damage[bit//8]|=1<<(bit&7);changed.append(at)
   if len(changed)==12:break
 write('wl',bytes(g.damage),Game.damage.offset);frames(3)
 cmd(f'RUN_TO {sym["ProcessSprites"]//2}');wait();video=read('vram',30*26)
 assert all(video[(at//26)*30+at%26+2]==32 for at in changed),'lost visual brick removal'
 def fresh_cpu():
  cmd('PACKET_INPUT 0 12 16');frames(4);cmd('PACKET_INPUT 0 0 16');frames(4);assert read('in_match')==b'\0'
  write('seats',[3,3,3,3]);cmd('PACKET_INPUT 0 8 16');frames(4);cmd('PACKET_INPUT 0 0 16');frames(4);assert read('in_match')==b'\1'
 def install(g):
  cmd(f'RUN_TO {sym["WL_Step"]//2}');wait();data=bytes(g)
  for offset in range(0,len(data),128):write('wl',data[offset:offset+128],offset)
 def initial(seed):
  g=Game();g.rng=seed;g.ready=60;g.alive=15;g.winner=255
  g.balls[0].x=g.balls[0].y=104*256;g.balls[0].timer=61
  for i in range(4):g.players[i].type=3;g.players[i].position=g.players[i].target=72;g.players[i].react=i*5
  return g
 # Exercise the four-ball maximum before checking an independent full round.
 fresh_cpu();stress=initial(42);stress.phase=1;stress.next_ball=4
 for i,(vx,vy) in enumerate(((1024,256),(-1024,-256),(256,-1024),(-256,1024))):
  stress.balls[i]=Ball(104*256,104*256,vx,vy,1,255)
 install(stress);frames(240);four_ball_missed=int.from_bytes(read('wl_missed_fields',2),'little');assert four_ball_missed==0
 # Run the same complete seeded round as the independently compiled host.
 fresh_cpu();install(initial(3));reference=json.loads((root/f'default/tests/cpu-reference-{a.arena}.json').read_text())[2]
 for n in range(0,18000,300):
  frames(300);g=game()
  print('CPU match',g.tick,'ticks, alive mask',g.alive,'missed',int.from_bytes(read('wl_missed_fields',2),'little'),flush=True)
  if n==900:native('battle.png')
  if g.phase==2:break
 else:raise AssertionError('no winner in five minutes')
 assert g.winner<4 and list(g.wins).count(1)==1
 assert g.winner==reference['winner'] and g.tick==reference['ticks'],('AVR/host disagreement',g.tick,g.winner,reference)
 native('winner.png');missed=int.from_bytes(read('wl_missed_fields',2),'little')
 cmd('LOGIC_TRACE MASK 4');cmd('LOGIC_TRACE ENABLE');cmd('LOGIC_TRACE CLEAR');frames(6)
 events=[];seq=0
 while True:
  r=cmd(f'LOGIC_TRACE READ {seq} 256');events+=r['events'];seq=r['next_seq']
  if not r['count']:break
 low=Counter(b['abs_cycle']-a['abs_cycle'] for a,b in zip(events,events[1:]) if a['value']==0 and b['value']==1)
 high=Counter(b['abs_cycle']-a['abs_cycle'] for a,b in zip(events,events[1:]) if a['value']==1 and b['value']==0)
 stack=cmd('STACK_PROBE');static_end=sym['__bss_end']&65535;assert stack['minimum_sp']>=static_end,(stack,static_end)
  # Verify rematch and return-to-setup through the real input/UI paths.
 frames(32);cmd('PACKET_INPUT 0 8 16');frames(4);cmd('PACKET_INPUT 0 0 16');frames(4);rematch=game()
 assert rematch.alive==15 and rematch.phase==0 and rematch.wins[g.winner]==1 and not any(rematch.damage)
 cmd('PACKET_INPUT 0 12 16');frames(4);cmd('PACKET_INPUT 0 0 16');frames(4);assert read('in_match')==b'\0'
 passed=missed==0 and {width for width in low if 130<=width<=140}=={136}
 result={'passed':passed,'arena':a.arena,'renderer_damage_overflow_checked':True,'four_ball_stress_frames':240,'four_ball_missed_fields':four_ball_missed,'rematch_and_setup_verified':True,'rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'mixed_input':{'pad_pixels':pad_move,'mouse_pixels':mouse_move,'simulation_ticks':dt,'no_mouse_backlog':True},'avr_matches_host_reference':True,'winner':g.winner,'match_ticks':g.tick,'missed_fields':missed,'first_missed_tick':int.from_bytes(read('wl_first_missed_tick',2),'little'),'first_missed_phase':read('wl_first_missed_phase')[0],'stack_gap_bytes':stack['minimum_sp']+1-static_end,'sync_low_cycles':dict(low),'sync_high_cycles':dict(high)}
 (out/'results.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result),flush=True)
 assert passed,result
 cmd('QUIT')
finally:
 if sock:sock.close()
 if proc.poll() is None:proc.terminate()
 proc.wait(timeout=10);log.close()
