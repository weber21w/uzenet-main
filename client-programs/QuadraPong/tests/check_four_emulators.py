#!/usr/bin/env python3
"""Four production ROMs, physical serial pad/mouse packets, real firmware OOB.

Room membership and Wi-Fi are replaced by a seeded authenticated UDP carrier.
Cold ESP provisioning is excluded: debugger marks an established UART session.
Targeted contact fixtures are installed before the first game capsule and simulation tick.
No game function or receive path is replaced.
"""
import argparse
import ctypes as C
import hashlib
import json
import os
from pathlib import Path
import shutil
import socket
import struct
import subprocess
import time
import threading

ROOT=Path(__file__).resolve().parents[1]
FW=ROOT.parents[1]/'custom-firmware'
p=argparse.ArgumentParser()
p.add_argument('--emulator',type=Path,default=ROOT/'default/test-emulator-source/cuzebox')
p.add_argument('--case',choices=['soak','close','far'],default='soak')
p.add_argument('--target',type=int,choices=range(4),default=1)
p.add_argument('--frames',type=int,default=2400)
p.add_argument('--delay',type=int,default=60,help='one-way UDP delay in ms')
p.add_argument('--jitter',type=int,default=80)
p.add_argument('--loss',type=int,default=5)
p.add_argument('--react',choices=['arrival','early'],default='arrival')
args=p.parse_args()
ROM_SHA=hashlib.sha256((ROOT/'default/QuadraPong.uze').read_bytes()).hexdigest()
OUT=ROOT/f'default/four-emulators/{args.case}-{args.target}-{args.delay}-{args.loss}-{args.react}'
OUT.mkdir(parents=True,exist_ok=True)
subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-fPIC','-shared','-I'+str(FW/'include'),
 *[str(FW/f'src/un_{n}.c') for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob','scores')],
 str(FW/'tests/relay_crypto.c'),str(ROOT/'tests/emulator_peer.c'),'-lcrypto','-o',str(OUT/'peer.so')],check=True)
lib=C.CDLL(str(OUT/'peer.so'));lib.fixture_reset(args.delay,args.jitter,args.loss)
sym={v[-1]:int(v[0],16) for l in subprocess.check_output(['avr-nm',ROOT/'default/QuadraPong.elf'],text=True).splitlines() if len(v:=l.split())==3}

# AI state is part of snapshots, so its size can grow without baking trailing
# GameState flag offsets into the emulator fixture. AVR fields have byte alignment.
GAME_SIZE=int(next(l.split()[1] for l in subprocess.check_output(['avr-nm','-S',ROOT/'default/QuadraPong.elf'],text=True).splitlines() if l.split()[-1]=='game'),16)
NEXT_BALL_OFFSET=GAME_SIZE-3
GAME_OVER_OFFSET=GAME_SIZE-2

class Api:
 def __init__(self,port):
  self.sock=socket.create_connection(('127.0.0.1',port),timeout=2);self.sock.settimeout(30)
  self.stream=self.sock.makefile('rb');json.loads(self.stream.readline())
 def cmd(self,s):
  self.sock.sendall((s+'\n').encode());r=json.loads(self.stream.readline());assert r.get('ok'),(s,r);return r
 def wait(self):
  until=time.monotonic()+30
  while time.monotonic()<until:
   if self.cmd('GET_STATE')['paused']:return
   time.sleep(.001)
  raise TimeoutError('emulator did not pause')
 def frames(self,n):self.cmd(f'RUN_FRAMES {n}');self.wait()
 def mem(self,region,addr,n):return bytes(self.cmd(f'READ_MEM {region} {addr&4095 if region=="SRAM" else addr} {n}')['values'])
 def write(self,region,addr,data):self.cmd(f'WRITE_MEM {region} {addr&4095 if region=="SRAM" else addr} '+' '.join(map(str,data)))
 def read(self,name,n=1):return self.mem('SRAM',sym[name],n)
 def val(self,name):return self.read(name)[0]

apis=[];procs=[];logs=[];now=0;fixed_tick=False
lock=threading.Lock();bridge_errors=[]
server=socket.socket();server.bind(('127.0.0.1',0));server.listen(4)
bridge_port=server.getsockname()[1]
def bridge_client(conn):
 try:
  conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
  while True:
   data=conn.recv(2,socket.MSG_WAITALL)
   if not data:return
   i,b=data
   with lock:
    lib.fixture_byte(i,b,now);reply=bytearray()
    while (v:=lib.fixture_take(i))>=0:reply.append(v)
   assert len(reply)<256
   conn.sendall(bytes([len(reply)])+reply)
 except BaseException as error:bridge_errors.append(repr(error))
 finally:conn.close()
def accept_bridge():
 for _ in range(4):
  conn,_=server.accept();threading.Thread(target=bridge_client,args=(conn,),daemon=True).start()
threading.Thread(target=accept_bridge,daemon=True).start()
def probe(i,extra=''):
 r=apis[i].cmd('NET_PROBE '+extra);assert not r['overrun'],(i,r)
 for b in r['tx']:lib.fixture_byte(i,b,now)
 return r
def packet(i,movement=0,click=False):
 # Seats 0 and 2 are pads; seats 1 and 3 are mice. Each uses physical port 0.
 if i%2==0:
  keys=(64 if movement<0 else 128 if movement>0 else 0) if i>=2 else (16 if movement<0 else 32 if movement>0 else 0)
  keys|=2 if click else 0
  apis[i].cmd(f'PACKET_INPUT 0 {keys} 16')
 else:
  v=(128 if movement<0 else 0)|min(abs(movement),127)
  hi=v if i>=2 else v<<8
  # AVR reads word one LSB first and extended data MSB first.
  reverse=int(f'{hi:016b}'[::-1],2)
  apis[i].cmd(f'PACKET_INPUT 0 {0x8000|(512 if click else 0)|(reverse<<16)} 32')
def state(i):
 a=apis[i];g=a.read('game',GAME_SIZE);m=a.mem('SPIRAM',0x2000,96);n=a.read('net',92)
 return dict(tick=struct.unpack_from('<H',g)[0],axes=[struct.unpack_from('<H',g,8+6*s+(2 if s<2 else 0))[0]//256 for s in range(4)],
  lives=[g[13+6*s] for s in range(4)],ball=list(struct.unpack_from('<HHhhH',g,32)),
  meta=list(struct.unpack_from('<HHHBBBBHhhHHBBBB',m)),bad=a.val('authority_bad'),phase=n[67],error=n[68],
  epochs=[struct.unpack_from('<H',m,b*24)[0]+(m[b*24+8]==1) for b in range(4)],
  owners=[m[b*24+7] if m[b*24+8]==1 else m[b*24+6] for b in range(4)],
  retained_offers=[m[b*24+20] for b in range(4)],
  audio_underruns=a.val('qp_audio_underruns'),
  missed_fields=int.from_bytes(a.read('online_overruns',2),'little'),
  sent=struct.unpack_from('<H',n,82)[0],over=g[GAME_OVER_OFFSET])
def step(moves=None,clicks=False):
 global now
 now+=17
 for i,a in enumerate(apis):
  if moves is not None:packet(i,moves[i],clicks)
  a.cmd(f'RUN_TO {sym["DrawGame"]//2}' if fixed_tick else 'RUN_FRAMES 1')
 for a in apis:a.wait()
 if fixed_tick:
  # Sample completed updates, so a memory read cannot mix next-tick axes
  # with the previous tick stamp. This does not skip AVR execution or UART.
  for a in apis:a.cmd('STEP_OUT')
  for a in apis:a.wait()
 for i in range(4):probe(i)
 assert not bridge_errors,bridge_errors
 with lock:lib.fixture_poll(now)
 for i in range(4):
  data=[]
  with lock:
   while (b:=lib.fixture_take(i))>=0:data.append(b)
  if data:probe(i,'RX '+' '.join(map(str,data)))

try:
 for i in range(4):
  d=OUT/str(i);d.mkdir(exist_ok=True);rom=d/'QuadraPong.uze';shutil.copy2(ROOT/'default/QuadraPong.uze',rom)
  assert hashlib.sha256(rom.read_bytes()).hexdigest()==ROM_SHA,'ROM changed during startup'
  with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
  (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nRenderPath=3\nSpiRamPagesMode=3\nDisplayGameOnly=1\nSystemMessages=0\n')
  log=(d/'emulator.log').open('w');logs.append(log)
  proc=subprocess.Popen([args.emulator.resolve()],cwd=d,stdout=log,stderr=log,
   env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'});procs.append(proc)
  for _ in range(100):
   try:a=Api(port);break
   except OSError:
    assert proc.poll() is None,(d/'emulator.log').read_text();time.sleep(.05)
  else:raise TimeoutError('API unavailable')
  apis.append(a);a.cmd('LOAD_ROM WAIT '+str(rom));a.frames(30)
  a.cmd('SET_INPUT 0 32 2');a.frames(2);a.cmd('SET_INPUT 0 0 3');a.frames(3)
  a.cmd('SET_INPUT 0 8 2');a.cmd(f'RUN_TO {sym["Uzenet_Begin"]//2}');a.wait()
  a.write('SRAM',sym['um_session_reusable'],[1]);probe(i,'ON');a.cmd('STACK_PROBE CLEAR')
  probe(i,f'PEER {bridge_port} {i}')
  a.cmd('SET_INPUT 0 0 1');packet(i);a.cmd(f'BREAK SET {sym["Uzenet_Play"]//2}')
 for field in range(500):
  step()
  if all(a.val('playing') for a in apis) and all(a.cmd('READ_REGS')['pc']==sym['Uzenet_Play']//2 for a in apis):break
 else:raise AssertionError(('startup failed',[state(i) for i in range(4)]))
 print('Four ROMs entered match',field,flush=True)
 # Start every scenario at the Uzenet_Play with empty game capsules.
 for i,a in enumerate(apis):
  if args.case=='soak':
   g=bytearray(a.read('game',GAME_SIZE));g[NEXT_BALL_OFFSET]=4
   for b,(x,y,vx,vy) in enumerate([(124,92,-768,0),(124,92,768,0),(124,92,0,-768),(124,92,0,768)]):
    struct.pack_into('<HHhhH',g,32+b*10,x*256,y*256,vx,vy,1)
   a.write('SRAM',sym['game'],g)
  if args.case!='soak':
   g=bytearray(a.read('game',GAME_SIZE));g[:2]=b'\0\0'
   for b in range(4):struct.pack_into('<HHhhH',g,32+b*10,124*256,92*256,0,0,0)
   g[NEXT_BALL_OFFSET]=4
   target=args.target;owner=1 if target==0 else 0
   axis=(128 if target<2 else 160) if args.case=='far' else (88 if target<2 else 120)
   at=48 if target<2 else 80
   if args.case=='close':at=axis-10 # strict slop boundary: input is necessary to save
   struct.pack_into('<H',g,8+6*target+(2 if target<2 else 0),axis*256)
   x,y,vx,vy=[(32,at,-1024,0),(216,at,1024,0),(at,32,0,-1024),(at,152,0,1024)][target]
   struct.pack_into('<HHhhH',g,32,x*256,y*256,vx,vy,1);a.write('SRAM',sym['game'],g)
   for b in range(4):
    # Remaining dormant balls stay owned by zero without spawn timers.
    meta=struct.pack('<HHHBBBBHhhHHBBBB',0,0,0,owner if b==0 else 0,255,0,15,0,-32768,0,0,0,0,0,0,0)
    a.write('SPIRAM',0x2000+b*24,meta)
   a.write('SPIRAM',0x2800,struct.pack('<H4B',0,*[struct.unpack_from('<H',g,8+6*s+(2 if s<2 else 0))[0]//256 for s in range(4)]))
  a.cmd('BREAK CLEAR ALL')
 fixed_tick=True
 saves=[];traces=[];last=[None]*4;movements=[0]*4;input_checks=0;save_tick=None;last_moves=[0]*4;response_checks=0
 stalled_fields=[0]*4
 motion_history=[[] for _ in range(4)];protected_save=False
 for field in range(args.frames):
  if args.case=='soak':moves=[(-127 if (field//19+i)%2 else 127) for i in range(4)]
  else:
   moves=[0]*4
   # Wait until the approaching offer is accepted, then react with the local controller.
   t=state(args.target)
   if (args.react=='early' or (t['meta'][3]==args.target and t['meta'][0]>=1)) and save_tick is None:
    moves[args.target]=-127 if args.case=='far' else -1
  if args.case=='soak' and field==400:
   with lock:lib.fixture_hold(now+1700)
  step(moves, args.case=='soak' and field%23==0)
  ss=[state(i) for i in range(4)]
  for i,s in enumerate(ss):
   assert not s['bad'] and s['phase']==4,(field,i,s)
   if field>3 and last[i] and s['tick']==last[i]['tick']:
    stalled_fields[i]+=1;print('Snapshot straddled update',field,i,s,flush=True)
   if last[i] and s['tick']!=last[i]['tick']:
    elapsed=(s['tick']-last[i]['tick'])&65535;delta=abs(s['axes'][i]-last[i]['axes'][i])
    assert delta<=4*elapsed,(field,i,delta,elapsed);movements[i]+=delta
    if moves[i] and delta:input_checks+=1
    if i%2==0 and moves[i] and moves[i]==last_moves[i] and elapsed==1:
     lo,hi=(48,128) if i<2 else (80,160)
     speed=min(abs(moves[i]),4) if i%2 else 4
     expected=max(lo,min(hi,last[i]['axes'][i]+(-speed if moves[i]<0 else speed)))
     assert s['axes'][i]==expected,('network delayed local input',field,i,expected,s)
     response_checks+=1
   motion_history[i].append((s['axes'][i],moves[i]))
   motion_history[i]=motion_history[i][-4:]
   h=motion_history[i]
   if i%2 and len(h)==4 and h[0][1] and all(v[1]==h[0][1] for v in h):
    lo,hi=(48,128) if i<2 else (80,160)
    if all(lo<v[0]<hi for v in h):
     speed=min(abs(h[0][1]),4);want=3*speed*(-1 if h[0][1]<0 else 1)
     # A debugger frame can straddle the foreground update. Mouse deltas
     # are consumed once per physical poll, even when two updates bracket
     # that boundary. Allow one poll of phase, never a network-sized wait.
     assert abs((h[-1][0]-h[0][0])-want)<=speed,('mouse input stalled',field,i,h)
     response_checks+=1
   last[i]=s
   last_moves[i]=moves[i]
  if args.case!='soak':
   s=ss[args.target];incoming=(s['ball'][2] if args.target<2 else s['ball'][3])*(1 if args.target in (1,3) else -1)
   if incoming<0 and save_tick is None:
    save_tick=s['tick'];saves.append({'field':field,'tick':save_tick,'axis':s['axes'][args.target],'epoch':s['meta'][0]})
    with lock:lib.fixture_saved(args.target)
   if save_tick is not None and 0<(s['tick']-save_tick)&65535<30:
    assert incoming<=0,('late update reversed local save',field,s)
   if field%10==0:traces.append({'field':field,'state':s})
   if args.case=='close':assert s['lives'][args.target]==11,(field,s)
   if args.case=='far' and s['lives'][args.target]==10 and not protected_save:
    # Fence this tested flight before the automatic serve creates a new one.
    for a in apis:a.write('SRAM',sym['game']+GAME_OVER_OFFSET,[1])
    protected_save=True
   if args.case=='close' and save_tick is not None and not protected_save and ((s['tick']-save_tick)&65535)>=30:
    # Isolate obsolete updates from a genuinely new return flight. Keep all
    # UART/application traffic live after the protected outgoing segment.
    for a in apis:a.write('SRAM',sym['game']+GAME_OVER_OFFSET,[1])
    protected_save=True
  if field%200==0:print(args.case,'field',field,'lives',[s['lives'] for s in ss],'epochs',[s['meta'][0] for s in ss],flush=True)
 stacks=[a.cmd('STACK_PROBE') for a in apis];gaps=[s['minimum_sp']+1-(sym['__bss_end']&65535) for s in stacks]
 assert min(gaps)>0,gaps
 if args.case=='close':assert save_tick is not None,ss
 if args.case=='far':assert save_tick is None and ss[args.target]['lives'][args.target]==10,(saves,ss)
 assert all(movements) if args.case=='soak' else True
 assert all(s['missed_fields']==0 for s in ss),('missed simulation fields',ss)
 assert all(s['audio_underruns']==0 for s in ss),('audio starvation',ss)
 # Freeze further physics after the measured window, while real UART/game
 # receive/epoch ACKs continue. This gives convergence a finite target.
 for a in apis:a.write('SRAM',sym['game']+GAME_OVER_OFFSET,[1])
 converged=False
 for drain in range(1200):
  step([0]*4)
  if drain%20:continue
  ss=[state(i) for i in range(4)]
  assert all(not s['bad'] and s['phase']==4 for s in ss),ss
  if all(len(set(tuple(s[key]) for s in ss))==1 for key in ('lives','epochs','owners')) and all(not any(s['retained_offers']) for s in ss):
   converged=True;break
 assert converged,('did not converge',ss)
 assert all(s['missed_fields']==0 for s in ss),ss
 stacks=[a.cmd('STACK_PROBE') for a in apis];gaps=[s['minimum_sp']+1-(sym['__bss_end']&65535) for s in stacks]
 assert min(gaps)>0,gaps
 if args.case=='close':assert lib.fixture_stat(5)>0,'No obsolete offer reached the ROM after the save'
 report=dict(passed=True,case=args.case,target=args.target,react=args.react,players=4,devices=['joypad','mouse','joypad','mouse'],
  frames=args.frames,one_way_delay_ms=args.delay,jitter_ms=args.jitter,loss_percent=args.loss,
  packets={k:lib.fixture_stat(i) for i,k in enumerate(['offered','dropped','delivered','duplicates','reordered','late_offers_consumed_after_save'])},
  saves=saves,states=ss,movement_pixels=movements,input_checks=input_checks,local_response_checks=response_checks,
  max_added_network_input_delay_fields=0,converged=True,drain_fields=drain,stack_gap_bytes=gaps,uart_overruns=0,
  boundary_snapshot_gaps=stalled_fields,
  missed_simulation_fields=[s['missed_fields'] for s in ss],
  rom_sha256=ROM_SHA,
  boundaries='Local authenticated carrier and established UART session; no public Room, physical ESP or cold provisioning')
 (OUT/'results.json').write_text(json.dumps(report,indent=2)+'\n');(OUT/'trace.json').write_text(json.dumps(traces,indent=2)+'\n')
 print(json.dumps(report),flush=True)
finally:
 for a in apis:a.sock.close()
 for proc in procs:
  proc.terminate()
  try:proc.wait(timeout=5)
  except subprocess.TimeoutExpired:proc.kill();proc.wait()
 for log in logs:log.close()
