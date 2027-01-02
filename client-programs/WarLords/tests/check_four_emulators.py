#!/usr/bin/env python3
"""Four actual AVR ROMs and production firmware OOB, with an impaired carrier."""
import argparse,ctypes as C,hashlib,json,os,shutil,socket,struct,subprocess,threading,time
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--firmware',type=Path,required=True)
p.add_argument('--arena',choices=('neo','classic'),default='neo');p.add_argument('--case',choices=('close','far','soak','terminal'),default='soak');p.add_argument('--target',type=int,choices=range(4),default=0)
p.add_argument('--frames',type=int,default=500);p.add_argument('--delay',type=int,default=60);p.add_argument('--jitter',type=int,default=80);p.add_argument('--loss',type=int,default=5)
a=p.parse_args();fw=a.firmware.resolve();out=root/f'default/four-emulators/{a.arena}-{a.case}-{a.target}-{a.delay}-{a.loss}';out.mkdir(parents=True,exist_ok=True)
rom=root/'default/WarLords.uze';romsha=hashlib.sha256(rom.read_bytes()).hexdigest();elf=rom.with_suffix('.elf')
subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-fPIC','-shared','-I'+str(fw/'include'),*[str(fw/f'src/un_{n}.c') for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob','scores')],str(fw/'tests/relay_crypto.c'),str(root/'tests/emulator_peer.c'),'-lcrypto','-o',str(out/'peer.so')],check=True)
lib=C.CDLL(str(out/'peer.so'));lib.fixture_reset(a.delay,a.jitter,a.loss)
sym={v[-1]:int(v[0],16) for line in subprocess.check_output(['avr-nm',elf],text=True).splitlines() if len(v:=line.split())==3}
class Ball(C.LittleEndianStructure):
 _pack_=1;_fields_=[('x',C.c_uint16),('y',C.c_uint16),('vx',C.c_int16),('vy',C.c_int16),('timer',C.c_uint16),('last',C.c_uint8)]
class Player(C.LittleEndianStructure):
 _pack_=1;_fields_=[(n,C.c_uint8) for n in ('type','position','target','react','hold','ball')]+[('direction',C.c_int8),('aim',C.c_int8)]
class Burst(C.LittleEndianStructure):
 _pack_=1;_fields_=[('tile',C.c_uint16),('life',C.c_uint8)]
class Game(C.LittleEndianStructure):
 _pack_=1;_fields_=[('rng',C.c_uint32),('tick',C.c_uint16),('ready',C.c_uint16),('balls',Ball*4),('players',Player*4),('damage',C.c_uint8*19),('bursts',Burst*4),('wins',C.c_uint8*4)]+[(n,C.c_uint8) for n in ('alive','phase','winner','next_ball','events','next_burst')]
assert C.sizeof(Game)==int(next(line.split()[1] for line in subprocess.check_output(['avr-nm','-S',elf],text=True).splitlines() if line.split()[-1]=='wl'),16)
class Api:
 def __init__(self,port):
  self.sock=socket.create_connection(('127.0.0.1',port),timeout=2);self.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);self.sock.settimeout(40);self.stream=self.sock.makefile('rb');json.loads(self.stream.readline())
 def cmd(self,text):
  self.sock.sendall((text+'\n').encode());r=json.loads(self.stream.readline());assert r.get('ok'),(text,r);return r
 def wait(self):
  end=time.monotonic()+40
  while not self.cmd('GET_STATE')['paused']:assert time.monotonic()<end;time.sleep(.001)
 def frames(self,n):self.cmd(f'RUN_FRAMES {n}');self.wait()
 def mem(self,space,addr,n):return bytes(self.cmd(f'READ_MEM {space} {addr&4095 if space=="SRAM" else addr} {n}')['values'])
 def read(self,name,n=1):return self.mem('SRAM',sym[name],n)
 def write(self,space,addr,data):self.cmd(f'WRITE_MEM {space} {addr&4095 if space=="SRAM" else addr} '+' '.join(map(str,data)))
 def game(self):return Game.from_buffer_copy(self.read('wl',C.sizeof(Game)))
apis=[];procs=[];logs=[];now=0;fixed=False;lock=threading.RLock();errors=[]
readers=ThreadPoolExecutor(4)
server=socket.socket();server.bind(('127.0.0.1',0));server.listen();bridge_port=server.getsockname()[1]
def bridge(conn):
 try:
  while True:
   request=conn.recv(2,socket.MSG_WAITALL)
   if not request:return
   i,b=request
   with lock:
    lib.fixture_byte(i,b,now);reply=bytearray()
    while (v:=lib.fixture_take(i))>=0:reply.append(v)
   assert len(reply)<256;conn.sendall(bytes([len(reply)])+reply)
 except BaseException as e:errors.append(repr(e))
 finally:conn.close()
def accept():
 for _ in range(4):
  conn,_=server.accept();threading.Thread(target=bridge,args=(conn,),daemon=True).start()
threading.Thread(target=accept,daemon=True).start()
def packet(i,delta=0):
 d=-delta if a.arena=='neo' and i in (1,3) else delta
 if i%2==0:
  keys=(64 if d<0 else 128 if d>0 else 0) if i==0 or a.arena=='classic' else (16 if d<0 else 32 if d>0 else 0);apis[i].cmd(f'PACKET_INPUT 0 {keys} 16')
 else:
  v=(128 if d<0 else 0)|min(abs(d),127);hi=v<<8 if a.arena=='neo' and i==1 else v;reverse=int(f'{hi:016b}'[::-1],2)
  apis[i].cmd(f'PACKET_INPUT 0 {0x8000|(reverse<<16)} 32')
def probe(i):
 r=apis[i].cmd('NET_PROBE');assert not r['overrun'],r
 for byte in r['tx']:lib.fixture_byte(i,byte,now)
 return r
def step(moves=None):
 global now
 now+=17
 with lock:lib.fixture_poll(now)
 for i in range(4):packet(i,(moves or [0]*4)[i])
 for api in apis:api.cmd(f'RUN_TO {sym["WN_Tick"]//2}' if fixed and a.case!='terminal' else 'RUN_FRAMES 1')
 for api in apis:api.wait()
 if fixed and a.case!='terminal':
  for api in apis:api.cmd('STEP_OUT')
  for api in apis:api.wait()
 with lock:
  for i in range(4):probe(i)
  lib.fixture_poll(now)
  for i in range(4):
   data=[]
   while (v:=lib.fixture_take(i))>=0:data.append(v)
   if data:apis[i].cmd('NET_PROBE RX '+' '.join(map(str,data)))
 assert not errors,errors
meta_format='<HHHBBBBHhhHHBBBB'
def state(i):
 api=apis[i];g=api.game();meta=struct.unpack(meta_format,api.mem('SPIRAM',0x2000,24))
 return {'tick':g.tick,'alive':g.alive,'phase':g.phase,'winner':g.winner,'axes':[x.position for x in g.players], 'damage':list(g.damage),'ball':(g.balls[0].x,g.balls[0].y,g.balls[0].vx,g.balls[0].vy,g.balls[0].timer,g.balls[0].last),'meta':meta,'clock':struct.unpack('<HHHhBHB',api.mem('SPIRAM',0x2300+(1 if a.target==0 else 0)*12,12)),'reach':struct.unpack('<HHBB',api.mem('SPIRAM',0x3500,6)),'bad':api.read('authority_bad')[0],'uart':api.read('uart_rx_faults')[0],'first_missed_tick':int.from_bytes(api.read('wl_first_missed_tick',2),'little'),'missed':int.from_bytes(api.read('wl_missed_fields',2),'little')}
def states():
 # Cartridges are paused here; independent debug sockets can be read together.
 return list(readers.map(state,range(4)))
def freeze():
 for api in apis:api.write('SRAM',sym['wl']+Game.phase.offset,[2])
try:
 for i in range(4):
  d=out/str(i);d.mkdir(exist_ok=True);cart=d/'WarLords.uze';shutil.copy2(rom,cart)
  with socket.socket() as listener:listener.bind(('127.0.0.1',0));port=listener.getsockname()[1]
  (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nRenderPath=3\nSpiRamPagesMode=3\nDisplayGameOnly=1\nSystemMessages=0\n')
  log=(d/'emulator.log').open('w');logs.append(log);proc=subprocess.Popen([str(a.emulator.resolve())],cwd=d,stdout=log,stderr=log,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'});procs.append(proc)
  for _ in range(100):
   try:api=Api(port);break
   except OSError:
    assert proc.poll() is None,(d/'emulator.log').read_text();time.sleep(.05)
  else:raise TimeoutError('API unavailable')
  apis.append(api);api.cmd('LOAD_ROM WAIT '+str(cart));api.frames(30)
  if a.arena=='classic':api.cmd('SET_INPUT 0 32 2');api.frames(2);api.cmd('SET_INPUT 0 0 3');api.frames(3)
  api.cmd('SET_INPUT 0 8 2');api.frames(2);api.cmd('SET_INPUT 0 0 3');api.frames(3)
  api.cmd('SET_INPUT 0 32 2');api.frames(2);api.cmd('SET_INPUT 0 0 3');api.frames(3)
  api.cmd('SET_INPUT 0 8 2');api.cmd(f'RUN_TO {sym["Uzenet_Begin"]//2}');api.wait()
  api.write('SRAM',sym['um_session_reusable'],[1]);api.cmd('NET_PROBE ON');api.cmd('STACK_PROBE CLEAR');api.cmd(f'NET_PROBE PEER {bridge_port} {i}')
  api.cmd('SET_INPUT 0 0 1');packet(i);api.cmd(f'BREAK SET {sym["Uzenet_Play"]//2}')
 for field in range(600):
  step()
  if all(api.read('in_match')==b'\1' and api.cmd('READ_REGS')['pc']==sym['Uzenet_Play']//2 for api in apis):break
 else:raise AssertionError(('startup failed',states()))
 print('Four cartridges entered match',field,flush=True)
 target=a.target;owner=1 if target==0 else 0
 flash=rom.read_bytes()[512:];initial_union=[0]*19
 for i,api in enumerate(apis):
  g=api.game();g.tick=0;g.ready=0;g.phase=1;g.next_ball=4
  for b in range(4):g.balls[b]=Ball(104*256,104*256,0,0,0,255)
  if a.case in ('soak','terminal'):
   for b,(vx,vy) in enumerate(((-724,-724),(724,-724),(-724,724),(724,724)) if a.arena=='classic' else ((0,-1024),(-1024,0),(1024,0),(0,1024))):g.balls[b]=Ball(104*256,104*256,vx,vy,1,255)
   if a.case=='terminal':
    for b in range(4):g.balls[b]=Ball(104*256,104*256,0,0,0,255)
    if i:g.alive&=~(1<<i)
   used=0
   for bit in range(152):
    cell=int.from_bytes(flash[sym['wl_classic_cells' if a.arena=='classic' else 'wl_fort_cells']+bit*2:sym['wl_classic_cells' if a.arena=='classic' else 'wl_fort_cells']+bit*2+2],'little');tile=flash[(sym['wl_classic_map'] if a.arena=='classic' else sym['field_map_new']+2)+cell];color=(tile-69)//4;fort=(0,1,3,2)[color] if 0<=color<4 else 255
    if fort==i and used<6:g.damage[bit//8]|=1<<(bit&7);initial_union[bit//8]|=1<<(bit&7);used+=1
  else:
   g.players[target].position=64 if a.case=='close' else 0
   g.balls[0]=Ball((86 if target==1 else 122 if target==2 else 104)*256,(86 if target==0 else 122 if target==3 else 104)*256,-1024 if target==1 else 1024 if target==2 else 0,-1024 if target==0 else 1024 if target==3 else 0,1,255)
  if a.arena=='classic' and a.case in ('close','far'):
   g.balls[0]=Ball((112 if target&1 else 96)*256,(112 if target&2 else 96)*256,724 if target&1 else -724,724 if target&2 else -724,1,255)
  api.write('SRAM',sym['wl'],bytes(g));api.write('SRAM',sym['wl_missed_fields'],[0,0])
  for b in range(4):api.write('SPIRAM',0x2000+b*24,struct.pack(meta_format,0,0,0,owner if a.case in ('close','far') and b==0 else 0,255,0,15,0,-32768,0,0,0,0,0,0,0))
  if a.case=='terminal' and i:
   api.write('SPIRAM',0x3600+i*10,struct.pack('<BBHHhh',i,0,104*256,104*256,0,0));api.write('SPIRAM',0x3640+i,[1])
  api.write('SPIRAM',0x2800,struct.pack('<H4B',0,*[x.position for x in g.players]));api.cmd('BREAK CLEAR ALL')
 if a.case=='terminal':
  fixed=True
  for field in range(1800):
   step([0]*4)
   ss=states()
   assert all(not s['bad'] and not s['uart'] for s in ss),ss
   if field%100==0:print('terminal field',field,'alive',[s['alive'] for s in ss],'phase',[s['phase'] for s in ss],'final',[api.read('authority_final')[0] for api in apis],flush=True)
   if all(api.read('wn_online')==b'\0' for api in apis):break
  else:raise AssertionError(('terminal did not drain',ss))
  assert all(s['phase']==2 and s['winner']==0 and s['alive']==1 and s['damage']==ss[0]['damage'] for s in ss),ss
  assert all((x&y)==x for x,y in zip(initial_union,ss[0]['damage']))
  assert all(s['missed']==0 for s in ss),ss
  assert apis[0].read('authority_confirmed')==b'\x0f' and all((api.read('authority_final')[0]&15)==15 for api in apis)
  gaps=[api.cmd('STACK_PROBE')['minimum_sp']+1-(sym['__bss_end']&65535) for api in apis];assert min(gaps)>0,gaps
  report={'passed':True,'arena':a.arena,'case':'terminal','players':4,'devices':['joypad','mouse','joypad','mouse'],'rom_sha256':romsha,'one_way_delay_ms':a.delay,'jitter_ms':a.jitter,'loss_percent':a.loss,'completed_at_field':field,'final_winner':0,'fort_damage_converged':True,'completion_barrier_acknowledged':True,'all_clients_returned_to_result':True,'stack_gap_bytes':gaps,'missed_fields':[s['missed'] for s in ss],'boundaries':'Established UART and authenticated local carrier; injected elimination records, no physical ESP or public Room service.'}
  (out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
  raise SystemExit(0)
 fixed=True;saved=False;protected=False;damaged=False;save_field=None;last=None;checks=0;moving=[0]*4;last_moves=[0]*4;max_epoch=0
 for field in range(a.frames):
  ss=states();moves=[0]*4
  if not protected:
   if a.case=='soak':moves=[4 if (field//23+i)%2 else -4 for i in range(4)]
   elif a.case=='far' or (ss[target]['meta'][0]>=1 and ss[target]['meta'][3]==target):moves[target]=4 if ss[target]['axes'][target]<72 else 0
  step(moves);new=states()
  for i,s in enumerate(new):
   assert not s['bad'] and not s['uart'],(field,i,s)
   assert not s['missed'],('missed field',field,i,s)
   assert all((old&cur)==old for old,cur in zip(ss[i]['damage'],s['damage'])),('brick resurrected',field,i)
   dt=(s['tick']-ss[i]['tick'])&65535;d=abs(s['axes'][i]-ss[i]['axes'][i]);assert d<=4*dt,(field,i,s,ss[i]);moving[i]+=d
   if not protected and moves[i] and dt==1 and 0<ss[i]['axes'][i]<144:
    expected=max(0,min(144,ss[i]['axes'][i]+moves[i]));previous=max(0,min(144,ss[i]['axes'][i]+last_moves[i]));assert s['axes'][i] in (expected,previous),('local input waited for network',field,i,s,ss[i])
    if last_moves[i]==moves[i]:assert s['axes'][i]==expected,('sustained local input waited for network',field,i,s,ss[i]);checks+=1
  ss=new;last_moves=moves[:];max_epoch=max(max_epoch,*[s['meta'][0] for s in ss])
  if a.case!='soak' and not protected:
   current=ss[target];saved=current['ball'][5]==target
   damaged=any(current['damage'])
   if a.case=='far':assert not saved,('unreachable save',field,current)
   if (a.case=='close' and saved) or (a.case=='far' and damaged):
    save_field=field;lib.fixture_saved(target) if saved else None;freeze();protected=True
  if protected and a.case=='close':assert ss[target]['ball'][5]==target,('stale update undid save',field,ss[target])
  if field%100==0:print(a.case,'field',field,'epochs',[s['meta'][0] for s in ss],'damage',[sum(x.bit_count() for x in s['damage']) for s in ss],flush=True)
  if any(s['phase']==2 for s in ss) and not protected:raise AssertionError(('unexpected early terminal state',ss))
 if a.case=='close':assert saved and protected,ss
 if a.case=='far':assert damaged and protected,ss
 if a.case=='soak':assert all(moving),moving
 freeze();converged=False
 for drain in range(1200):
  step([0]*4)
  if drain%20:continue
  ss=states()
  if all(s['damage']==ss[0]['damage'] and s['alive']==ss[0]['alive'] for s in ss) and all(apis[i].read('rendered_damage',19)==bytes(ss[i]['damage']) for i in range(4)):
   if all(not apis[i].mem('SPIRAM',0x2000+b*24+20,1)[0] for i in range(4) for b in range(4)):converged=True;break
 assert converged,('no world convergence',ss)
 assert all(s['missed']==0 for s in ss),('missed local fields',ss)
 if a.case=='soak':
  assert all((x&y)==x for x,y in zip(initial_union,ss[0]['damage']))
  assert sum(x.bit_count() for x in ss[0]['damage'])>sum(x.bit_count() for x in initial_union),('no live fort impacts',ss)
  assert max_epoch>0,('no live trajectory handoff',ss)
 gaps=[api.cmd('STACK_PROBE')['minimum_sp']+1-(sym['__bss_end']&65535) for api in apis];assert min(gaps)>0,gaps
 report={'passed':True,'arena':a.arena,'case':a.case,'target':target,'rom_sha256':romsha,'players':4,'devices':['joypad','mouse','joypad','mouse'],'frames':a.frames,'one_way_delay_ms':a.delay,'jitter_ms':a.jitter,'loss_percent':a.loss,'packets':{k:lib.fixture_stat(i) for i,k in enumerate(('offered','dropped','delivered','duplicates','reordered','late_offers_after_save'))},'local_response_checks':checks,'maximum_ball0_epoch':max_epoch,'destroyed_bricks':sum(x.bit_count() for x in ss[0]['damage']),'movement':moving,'protected_at_field':save_field,'damage_converged':True,'renderer_converged':True,'drain_fields':drain,'stack_gap_bytes':gaps,'missed_fields':[s['missed'] for s in ss],'states':ss,'boundaries':'Established UART and an authenticated local carrier; no physical ESP or public Room service.'}
 (out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
finally:
 readers.shutdown(wait=True)
 for api in apis:api.sock.close()
 for proc in procs:
  proc.terminate()
  try:proc.wait(timeout=5)
  except subprocess.TimeoutExpired:proc.kill();proc.wait()
 for log in logs:log.close()
 server.close()
