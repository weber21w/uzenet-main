"""Two actual RCF1 AVR ROMs with the real UART-v4 ESP endpoint fixture."""
import ctypes as C,json,os,re,shutil,socket,struct,subprocess,sys,time
from pathlib import Path
R=Path(__file__).resolve().parents[1];U=R.parents[2]/'uzebox-master';F=R.parents[1]/'custom-firmware';S=U/'demos/SFA2';D=R/'build'/os.environ.get('RCP_TEST_DIRECTORY','network-avr');D.mkdir(parents=True,exist_ok=True)
B=Path(os.environ.get('RCP_TEST_ROM_DIRECTORY',str(R/'default')))
sys.path.insert(0,str(R/'tools'));from emulator_api import Api

def run(*args):return subprocess.check_output(list(map(str,args)),cwd=R,text=True)
symbols={v[-1]:int(v[0],16) for line in run('avr-nm',B/'RcProAm.elf').splitlines() if len(v:=line.split())==3}
if 'cars' not in symbols:symbols['cars']=next(at for name,at in symbols.items() if name.startswith('cars.'))
fields=['serial.phase','serial.pending','serial.length','stage','mask','local','op','fence','seen','phase']
(D/'layout.c').write_text('#include <stddef.h>\n#include "rcp_online.h"\nconst unsigned short offsets[]={'+','.join('offsetof(RcpOnline,'+f+')' for f in fields)+'};\n')
run('avr-gcc','-mmcu=atmega644','-Os','-fdata-sections','-I'+str(R),'-I'+str(F/'client'),'-I'+str(F/'include'),'-c',D/'layout.c','-o',D/'layout.o')
run('avr-objcopy','-O','binary','-j','.rodata.offsets',D/'layout.o',D/'layout.bin');offsets=dict(zip(fields,struct.unpack('<'+'H'*len(fields),(D/'layout.bin').read_bytes())))
if os.environ.get('RCP_ACTUAL_ROOM'):
 room=R.parents[1]/'uzenet-room'
 run('cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared','-I'+str(F/'include'),*[F/'src'/('un_'+n+'.c') for n in ('wire','endpoint','services','game','client','direct','pace','oob')],room/'rcf1_avr_fixture.c',R.parents[1]/'uzenet-identity/uzenet-identity-client.c',R.parents[1]/'uzenet-audit/native.c','-lssl','-lcrypto','-pthread','-o',D/'peer.so')
else:
 (D/'peer.c').write_text((R/'tools/network_peer_fixture.c').read_text())
 run('cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared','-I'+str(F/'include'),*[F/'src'/('un_'+n+'.c') for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')],F/'tests/relay_crypto.c',D/'peer.c','-lcrypto','-o',D/'peer.so')
players=int(os.environ.get('RCP_PEERS','2'));assert 1<=players<=4
entry_delay=int(os.environ.get('RCP_ENTRY_DELAY_FIELDS','210'))
lib=C.CDLL(str(D/'peer.so'));lib.fixture_players(players);lib.fixture_reset()
def frame(kind,payload):
 data=bytes([kind])+bytes(payload);crc=0
 for b in data:
  crc^=b
  for _ in range(8):crc=((crc<<1)^(7 if crc&128 else 0))&255
 return bytes([126])+b''.join(bytes([125,b^32]) if b in (125,126) else bytes([b]) for b in data+bytes([crc]))+bytes([126])
apis=[];procs=[];logs=[];ack=[0]*players;entered=[False]*players;now=0
screens=[[] for _ in range(players)];max_clock_delta=0;snaps=0
cadence=[[] for _ in range(players)];target_fields=int(os.environ.get('RCP_CADENCE_FIELDS','180'))
profile_start=[]
stage_trace=bool(os.environ.get('RCP_STAGE_TRACE'));stage_events=[[] for _ in range(players)];stage_cursor=[0]*players;stage_started=[False]*players
update_trace=bool(os.environ.get('RCP_UPDATE_TRACE'))
if stage_trace:assert 'rcp_trace_mark' in symbols
pressure=bool(os.environ.get('RCP_RENDER_PRESSURE'));skipped=[[] for _ in range(players)];late=[0]*players
deadline=[0]*players
frame_details=[[] for _ in range(players)]
map_checks=0
mouse_frames=0
catalog=(R/'assets/track_catalog.bin').read_bytes() if os.environ.get('RCP_VERIFY_MAP_READS') else b''
art=(R/'assets/car_sprites.c').read_text().split('rcproam_car_frame_pixels',1)[1].split('={',1)[1].split('};',1)[0]
art=bytes(int(v,16) for v in re.findall(r'0x([0-9a-f]{2})',art))

def missing_cars(i,cars):
 fine=mem(i,'rcproam_vm',14)[12:14];n=mem(i,'rcproam_vm_ram_tile_used')[0]
 cells=set(struct.unpack('<'+'H'*n,mem(i,'rcproam_vm_ram_tiles_list',n*2)))
 missing=0
 for car in range(4):
  x,y,visible,o,_=cars[car*5:car*5+5]
  if not visible:return None
  f=min(o%32,32-o%32);frame=art[128*f:128*(f+1)]
  required=set()
  for py in range(16):
   for px in range(16):
    v=frame[py*8+px//2]>>(0 if px&1 else 4)&15
    if v:
     tx=(x+fine[0]+(15-px if o>32 else px))//8
     ty=(y+fine[1]+(15-py if 16<o<=48 else py))//8
     required.add(ty*256+tx)
  missing+=not required<=cells
 return missing
emulator=Path(os.environ.get('RCP_TEST_EMULATOR',str(R/'build/emulator-sd/cuzebox')))
def mem(i,n,count=1):return apis[i].memory('SRAM',symbols[n],count)
def val(i,f):return apis[i].memory('SRAM',symbols['net']+offsets[f],1)[0]
def write(i,n,data,offset=0):apis[i].command(f'WRITE_MEM SRAM {(symbols[n]+offset)&65535} '+' '.join(map(str,data)))
def probe(i,extra=''):
 p=apis[i].command('NET_PROBE '+extra);assert not p['overrun'],(i,p)
 for b in p['tx']:lib.fixture_byte(i,b,now)
 return p
try:
 for i in range(players):
  directory=D/str(i);directory.mkdir(exist_ok=True);rom=directory/'RcProAm.uze';shutil.copy2(B/'RcProAm.uze',rom)
  with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
  (directory/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nResidentBootloader=0\nSdTimingPreset=3\n'+
      ('SystemMessages=0\n' if os.environ.get('RCP_HUD_SCROLL_PROBE') or os.environ.get('RCP_RESULTS_SCROLL_PROBE') else ''))
  log=(directory/'emulator.log').open('w');logs.append(log)
  p=subprocess.Popen([str(emulator),str(rom)],cwd=directory,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software',**({'CUZE_TRACE_SRAM':str(symbols['rcp_trace_mark' if stage_trace else 'results']&4095)} if stage_trace or update_trace else {})},stdout=log,stderr=log);procs.append(p)
  for _ in range(150):
   try:a=Api(port,False);break
   except OSError:assert p.poll() is None;time.sleep(.1)
  apis.append(a);a.command('LOAD_ROM WAIT '+str(rom));a.command('SD_TRACE ENABLE');a.command('STACK_PROBE CLEAR')
  a.command(f'RUN_TO {symbols["SetRenderingParameters"]//2}');a.wait();a.command("STEP_OUT");a.wait()
  assert mem(i,'render_lines_count')==bytes([224]) and mem(i,'first_render_line')==bytes([20])
  for block in range(30):
   a.frames(60)
   if mem(i,'render_lines_count')==b'\x01':assert mem(i,'first_render_line')==bytes([120])
   if block%5==0:print('boot',i,block,'diag',list(mem(i,'rcproam_vm_diag_color')),'ready',list(mem(i,'rcproam_vm_ready')),'loader',list(a.memory('SRAM',1280,42)),flush=True)
   if mem(i,'rcproam_vm_ready')==b'\x01':break
   if mem(i,'rcproam_vm_diag_color')==b'\xe4':
    status=a.command('SD_TRACE STATUS');print('trace',status,flush=True)
    print(a.command('SD_TRACE READ '+str(max(status.get('first_seq',0),status.get('first_seq',0)+status.get('count',32)-32))+' 32'),flush=True)
    raise AssertionError('SD read failed')
  else:
   print(a.command('STACK_PROBE'),a.command('SD_STATUS'),a.command('SD_TRACE READ 0 32'),flush=True)
   raise AssertionError('SD boot timed out')
  assert mem(i,'render_lines_count')==bytes([192])
  assert mem(i,'first_render_line')==bytes([36])
  a.screenshot(directory/'title.png');a.command('STACK_PROBE CLEAR');probe(i,'ON')
  # Actual title navigation selects the UzeNet entry.
  a.command('SET_INPUT 0 32 2');a.frames(2);a.command('SET_INPUT 0 0 2');a.frames(2)
  a.command('SET_INPUT 0 8 2');a.frames(2);a.command('SET_INPUT 0 0 1')
 for field in range(1600):
  now+=17
  for i,a in enumerate(apis):
   screen=mem(i,'ui')[0];screens[i].append(screen)
   keys=0
   # Host chooses defaults; both owners buy and ready using the real menus.
   if screen in (1,2) and field%20==0:
    keys=8
    if screen==1 and os.environ.get('RCP_GP') and not(mem(i,'ui',6)[5]&64):keys=128 if mem(i,'ui',2)[1]==3 else 32
   if screen==3 and val(i,'stage')==1 and val(i,'local')==1 and field%20==0:keys=8
   if screen==7:
    ready=mem(i,'rcp_series',13)[12]
    if not (ready&(1<<i)):
     keys=256 if field%35==0 else 8 if field%35==10 else 0
   if screen==5 and mem(i,'race_phase')[0] in (1,2,3):keys=1|(128 if (field//50+i)%2 else 64)
   before=int.from_bytes(mem(i,'results',2),'little')
   running=screen==5 and mem(i,'race_phase')[0]==2
   if running and (stage_trace or update_trace) and not stage_started[i]:
    a.command('MEM_TRACE CLEAR');a.command('MEM_TRACE ENABLE');stage_started[i]=True
   if running and pressure:
    # Keep all four cars visible and separated while exercising orientations
    # and pixel alignments. Identical physical workload for both ROM builds.
    cars=bytearray(156)
    for car in range(4):
     move=(field*3)%128 if os.environ.get('RCP_CAMERA_PRESSURE') else 0
     x=512+move+40*(car&1)+(field&7 if car else 0)
     y=512+move+40*(car>>1)+((field>>3)&7 if car else 0)
     cars[39*car+2:39*car+7]=struct.pack('<HHB',x,y,(4*(field+car*7)+128)&255)
    write(i,'phys',cars);write(i,'cam_mode',[0]);write(i,'pos_flash',
        [0xc0]*4 if os.environ.get('RCP_BADGE_PRESSURE') else [0]*4);write(i,'cars',[0]*20,20)
    keys=0
    late[i]=mem(i,'rcp_mux_late')[0]
   display_cars=mem(i,'cars',20) if pressure and running else b''
   camera_before=apis[i].memory('SRAM',symbols['rcproam_vm']+8,4) if running else b''
   a.command(f'SET_INPUT 0 {keys} 1')
   if os.environ.get('RCP_MOUSE_PROBE'):a.command('SET_INPUT 1 32768 10000')
   a.frames(1);probe(i)
   if running and os.environ.get('RCP_MOUSE_PROBE'):
    # Debug pauses can land inside the reader while it shifts this word in
    # place. A small number of partial samples is expected on long frames.
    if int.from_bytes(mem(i,'joypad2_status_lo',2),'little')&32768:mouse_frames+=1
   if stage_started[i]:
    status=a.command('MEM_TRACE STATUS');end=status['first_seq']+status['count']
    assert stage_cursor[i]>=status['first_seq'],'stage trace overflow'
    while stage_cursor[i]<end:
     reply=a.command(f'MEM_TRACE READ {stage_cursor[i]} {min(64,end-stage_cursor[i])}')
     stage_events[i]+=reply['events'];stage_cursor[i]=reply['next_seq']
   if running and catalog:
    slot=(mem(i,'rcp_track_bank')[0]-24)//2;assert 0<=slot<14
    track=catalog[slot*0x20000:(slot+1)*0x20000]
    data=mem(i,'phys',156)
    for car in range(4):
     c=data[car*39:(car+1)*39]
     if c[17]&64:
      x,y=c[19:21];want=bytes(track[(y+b)*128+x+a] for a in range(4) for b in range(4))
      assert c[21:37]==want,(i,field,car,x,y,list(c[21:37]),list(want))
      map_checks+=1
    if 'line_cached' in symbols and 'line_point' in symbols:
     at=mem(i,'line_cached')[0]
     if at!=255:
      # lb() publishes its requested index before waiting for the gated
      # transfer. A frame boundary may still hold the previous complete run.
      cached=mem(i,'line_point',15)
      assert any(cached==track[0x4000+j*5:0x4000+j*5+15] for j in range(235)),(i,field,at,list(cached))
   if running and mem(i,'race_phase')[0]==2:
    cadence[i].append((int.from_bytes(mem(i,'results',2),'little')-before)&65535)
    camera_after=apis[i].memory('SRAM',symbols['rcproam_vm']+8,4)
    frame_details[i].append(dict(field=field,updates=cadence[i][-1],camera_before=list(struct.unpack('<HH',camera_before)),camera_after=list(struct.unpack('<HH',camera_after))))
    if pressure:
     if cadence[i][-1]==1:
      missing=missing_cars(i,display_cars)
      if missing is not None:skipped[i].append(missing)
     deadline[i]+=(mem(i,'rcp_mux_late')[0]-late[i])&255
   if field<entry_delay:assert screen==3,(i,field,screen)
   if field>=entry_delay and val(i,'serial.phase')==3 and not ack[i]:probe(i,'ACK 1');ack[i]=field+3
   if ack[i] and field>=ack[i] and not entered[i]:
    probe(i,'ACK 0');probe(i,'RX '+' '.join(map(str,frame(0x80,[85,78,4,2,255,1,0,7,6,40]))));entered[i]=True
   assert val(i,'stage')!=4,(i,field,{f:val(i,f) for f in fields},list(mem(i,'ui',6)),list(mem(i,'net',26)),a.command('STACK_PROBE'))
  lib.fixture_poll(now)
  for i in range(players):
   data=[]
   while (b:=lib.fixture_take(i))>=0:data.append(b)
   if data:probe(i,'RX '+' '.join(map(str,data)))
  if field%100==0:print('field',field,'ui',[mem(i,'ui')[0] for i in range(players)],'net',[[val(i,f) for f in fields] for i in range(players)],'fixture',[lib.fixture_state(i) for i in range(players)],flush=True)
  if all(mem(i,'ui')[0]==5 and mem(i,'race_phase')[0] in (2,3) for i in range(players)):
   snaps+=1
   if snaps==1 and os.environ.get('RCP_PROFILE'):
    for i,a in enumerate(apis):
     a.command('PROFILE CLEAR');a.command('PROFILE ON')
     profile_start.append(dict(cycle=a.command('READ_REGS')['cycle'],clock=int.from_bytes(mem(i,'results',2),'little')))
   if snaps==target_fields:
    for i,a in enumerate(apis):a.screenshot(D/str(i)/'racing.png')
    # Remote car must be owned by the peer and have moved from its grid.
    assert all(val(i,'seen')==15 for i in range(players))
    break
 assert snaps>=target_fields,(snaps,[screens[i][-20:] for i in range(players)])
 if stage_trace or update_trace:
  for i,events in enumerate(stage_events):(D/f'{"stage" if stage_trace else "update"}-events-{i}.json').write_text(json.dumps(events))
 if os.environ.get('RCP_PROFILE'):
  functions=[]
  for line in run('avr-nm','-S','--size-sort',B/'RcProAm.elf').splitlines():
   v=line.split()
   if len(v)==4 and v[2].lower()=='t':functions.append((int(v[0],16),int(v[1],16),v[3]))
  for i,a in enumerate(apis):
   a.command('PROFILE OFF');end=a.command('READ_REGS')['cycle'];samples=[]
   for block in range(0,32768,4*32):
    for reply in a.commands([f'READ_PROFILE {at} 32' for at in range(block,min(block+4*32,32768),32)]):
     assert len(reply['samples'])==32
     samples.extend(reply['samples'])
   elapsed=(end-profile_start[i]['cycle'])&0xffffffff
   assert sum(s['cycles'] for s in samples)==elapsed,(elapsed,sum(s['cycles'] for s in samples))
   full=dict(cycles=elapsed,fields=target_fields-1,updates=(int.from_bytes(mem(i,'results',2),'little')-profile_start[i]['clock'])&65535,
    samples=[s for s in samples if s['hits']],symbols=run('avr-nm','-n','--defined-only',B/'RcProAm.elf'))
   (D/f'profile-full-{i}.json').write_text(json.dumps(full));costs=[]
   for at,size,name in functions:
    region=samples[at//2:(at+size)//2];cycles=sum(v['cycles'] for v in region);hits=sum(v['hits'] for v in region)
    costs.append(dict(name=name,cycles=cycles,hits=hits))
   (D/f'profile-{i}.json').write_text(json.dumps(sorted(costs,key=lambda v:-v['cycles']),indent=2))
 print('CADENCE',json.dumps([dict(fields=len(v),updates=sum(v),fps=60*sum(v)/len(v),missed=sum(n==0 for n in v)) for v in cadence]),flush=True)
 for i,details in enumerate(frame_details):
  gaps=[];gap=0
  for entry in details:
   gap+=1
   if entry['updates']:gaps.append(gap);gap=0
  ordered=sorted(gaps)
  tail=dict(update_gap_fields_max=max(gaps),update_gap_fields_p99=ordered[min(len(ordered)-1,int(len(ordered)*.99))],missed_fields=sum(e['updates']==0 for e in details),frames=details)
  (D/f'frame-times-{i}.json').write_text(json.dumps(tail,indent=2))
  print('FRAME_TAIL',i,json.dumps({k:v for k,v in tail.items() if k!='frames'}),flush=True)
 if os.environ.get('RCP_TIMING'):
  a=apis[0];a.command('LOGIC_TRACE MASK 4');a.command('LOGIC_TRACE CLEAR');a.command('LOGIC_TRACE ENABLE')
  a.frames(1);a.command('LOGIC_TRACE DISABLE')
  status=a.command('LOGIC_TRACE STATUS');events=[];seq=status['first_seq']
  while seq<status['first_seq']+status['count']:
   reply=a.command(f'LOGIC_TRACE READ {seq} 256');events+=reply['events'];seq=reply['next_seq']
  (D/'sync-timing.json').write_text(json.dumps(events))
  falls=[e for e in events if e['type']=='SYNC' and e['value']==0]
  rises=[e for e in events if e['type']=='SYNC' and e['value']!=0]
  widths=[r['abs_cycle']-f['abs_cycle'] for f in falls for r in rises if 0<r['abs_cycle']-f['abs_cycle']<200]
  intervals=[b['abs_cycle']-a['abs_cycle'] for a,b in zip(falls,falls[1:])]
  assert intervals.count(1820)>=240,(len(events),intervals[:40])
  assert widths.count(136)>=240,widths[:40]
  # Ordinary blanking ISR entry can jitter by one clock. The fused visible
  # body, including the HUD split, must stay exact.
  assert all(v in (910,1819,1820,1821) for v in intervals),set(intervals)
  visible=[b['abs_cycle']-a['abs_cycle'] for a,b in zip(falls,falls[1:]) if 36<=a['row']<226]
  assert len(visible)==190 and all(v==1820 for v in visible),visible
  print('PASS actual AVR HSync: 1820-clock scanlines and 136-clock pulses',flush=True)
 if os.environ.get('RCP_PROFILE_ONLY'):sys.exit(0)
 def menu_step(keys,fields=1):
  global now
  for _ in range(fields):
   now+=17
   for i,a in enumerate(apis):
    a.command(f'SET_INPUT 0 {keys if i==0 else 0} 1');a.frames(1);probe(i)
   lib.fixture_poll(now)
   for i in range(players):
    data=[]
    while (b:=lib.fixture_take(i))>=0:data.append(b)
    if data:probe(i,'RX '+' '.join(map(str,data)))
 def menu_press(key):
  # A human press spans more than one field. A one-field pulse can expire
  # while the analysis renderer or the longer mouse transaction is running.
  menu_step(key,3);menu_step(0,12)
 if os.environ.get('RCP_HUD_SCROLL_PROBE') or os.environ.get('RCP_RESULTS_SCROLL_PROBE') or os.environ.get('RCP_DUST_PROBE') or os.environ.get('RCP_OPACITY_PROBE'):
  def scroll_pump(fields=1):
   global now
   now+=17*fields
   for i,a in enumerate(apis):
    if i:a.frames(fields)
    probe(i)
   lib.fixture_poll(now)
   for i in range(players):
    data=[]
    while (b:=lib.fixture_take(i))>=0:data.append(b)
    if data:probe(i,'RX '+' '.join(map(str,data)))
 if os.environ.get('RCP_DUST_PROBE'):
  from probe_dust_avr import check_dust
  check_dust(apis[0],symbols,D/'dust-probe',scroll_pump)
 if os.environ.get('RCP_HUD_SCROLL_PROBE'):
  from probe_hud_scroll_avr import check_hud_scroll
  check_hud_scroll(apis[0],symbols,D/'hud-scroll',scroll_pump,
      require_stable=os.environ.get('RCP_HUD_SCROLL_PROBE')!='record')
 if os.environ.get('RCP_OPACITY_PROBE'):
  from probe_opacity_avr import check_opacity
  check_opacity(apis[0],symbols,D/'opacity-probe',scroll_pump)
 if os.environ.get('RCP_MENU_SAFETY'):
  menu_press(8);assert mem(0,'ui',2)==bytes([8,0])
  menu_press(32);assert mem(0,'ui',2)==bytes([8,1])
  menu_press(1);assert mem(0,'ui')[0]==5,'B on Quit must resume'
  menu_press(8);assert mem(0,'ui',2)==bytes([8,0])
  menu_press(256);assert mem(0,'ui')[0]==5,'default Back must resume'
  print('PASS pause safety: default Back, cursor movement, B cancels Quit, A resumes',flush=True)
 # Force only the race-complete UI transition to exercise the name renderer
 # and its stack use; natural finish/scoring is covered by native race tests.
 for i,a in enumerate(apis):
  a.command('SET_INPUT 0 0 1');write(i,'ui',[6,1]);write(i,'ui',[1],4)
 for field_names in range(120):
  now+=17
  for i,a in enumerate(apis):a.frames(1);probe(i)
  lib.fixture_poll(now)
  for i in range(players):
   data=[]
   while (b:=lib.fixture_take(i))>=0:data.append(b)
   if data:probe(i,'RX '+' '.join(map(str,data)))
 for i,a in enumerate(apis):
  assert mem(i,'ui')[0]==6
  a.screenshot(D/str(i)/'drivers.png')
  a.command('SET_INPUT 0 4 8');a.frames(4);a.command('SET_INPUT 0 0 8');a.frames(4)
  assert mem(i,'ui',2)==bytes([6,0]),(i,list(mem(i,'ui',6)),a.command('STACK_PROBE'))
  a.screenshot(D/str(i)/'analysis.png')
 if os.environ.get('RCP_RESULTS_SCROLL_PROBE'):
  from probe_results_scroll_avr import check_results_scroll
  check_results_scroll(apis[0],symbols,D/'results-scroll',scroll_pump,
      require_correct=os.environ.get('RCP_RESULTS_SCROLL_PROBE')!='record')
 if os.environ.get('RCP_MENU_SAFETY'):
  menu_press(1);assert mem(0,'ui',2)==bytes([9,0]),'B on analysis must open Continue/Quit'
  menu_press(32);assert mem(0,'ui',2)==bytes([9,1])
  menu_press(1);assert mem(0,'ui',2)==bytes([6,0]),'B on Quit must return to analysis'
  menu_press(8);assert mem(0,'ui',2)==bytes([9,0]),('Continue must be the default',list(mem(0,'ui',6)))
  apis[0].screenshot(D/'continue-quit.png')
  assert val(0,'local')==1 and val(0,'stage')==3
  print('PASS analysis safety: B opens choices, Quit requires cursor, B cancels, session retained',flush=True)
 repeated=False
 if os.environ.get('RCP_REPEAT_RACE'):
  # Exercise the real intermission -> setup -> second race path without a
  # new module handshake. Only the first finish was forced by the UI test.
  seats=[val(i,'local') for i in range(players)]
  second_fields=0
  for repeat_field in range(1800):
   now+=17
   for i,a in enumerate(apis):
    screen=mem(i,'ui')[0];keys=0
    # WAIT is also the ordinary setup-ready fence; it is not a reconnect.
    assert screen not in (0,4),(i,repeat_field,screen,'session left between races')
    if i==0 and screen in (6,9,1,2) and repeat_field%20==0:keys=8
    if screen==7 and not(mem(i,'rcp_series',13)[12]&(1<<i)) and repeat_field%20==10:keys=8
    a.command(f'SET_INPUT 0 {keys} 1');a.frames(1);probe(i)
    assert val(i,'local')==seats[i] and val(i,'stage')!=4
   lib.fixture_poll(now)
   for i in range(players):
    data=[]
    while (b:=lib.fixture_take(i))>=0:data.append(b)
    if data:probe(i,'RX '+' '.join(map(str,data)))
   if all(mem(i,'ui')[0]==5 and mem(i,'race_phase')[0]==2 for i in range(players)):
    second_fields+=1
    if second_fields==30:break
  assert second_fields==30,'second race failed to start'
  if os.environ.get('RCP_GP'):assert all((mem(i,'rcp_series',14)[13]&3)==1 for i in range(players)),'GP did not advance to round two'
  repeated=True
  print('PASS same-session second race: seats retained, no title or module handshake',flush=True)
 stacks=[a.command('STACK_PROBE') for a in apis];gaps=[s['minimum_sp']+1-(symbols['__bss_end']&65535) for s in stacks]
 assert min(gaps)>0,(stacks,gaps)
 assert all(mem(i,'rcp_late_prepares')==b'\x00' for i in range(players))
 report=dict(passed=True,players=players,fields=field+1,racing_fields=snaps,stack=stacks,stack_gap=gaps,uart_overruns=0,map_read_checks=map_checks,cadence=[dict(fields=len(v),updates=sum(v),fps=60*sum(v)/len(v),missed=sum(n==0 for n in v)) for v in cadence],hardware_tested=False)
 if repeated:report['same_session_second_race']=True
 if os.environ.get('RCP_GP'):report['gp']=True
 if os.environ.get('RCP_MENU_SAFETY'):report['menu_safety']=True
 if pressure:
  report['sprite_pressure']=[dict(fields=len(v),skipped=sum(v),flicker_fields=sum(n>0 for n in v),deadline=deadline[i]) for i,v in enumerate(skipped)]
  report['sprite_pressure_sampling']='Per-field descriptors may differ from the prepared image. Use RCP_OPACITY_PROBE for matched car omission/pixel measurements.'
 if os.environ.get('RCP_MOUSE_PROBE'):
  assert mouse_frames>=target_fields*9//10,'mouse signature missing during benchmark'
  report['mouse_signature_samples']=mouse_frames
 (D/'results.json').write_text(json.dumps(report,indent=2));print(json.dumps(report),flush=True)
finally:
 for a in apis:a.close()
 for p in procs:
  p.terminate()
  try:p.wait(timeout=5)
  except subprocess.TimeoutExpired:p.kill();p.wait()
 for log in logs:log.close()
