"""Two actual Joust ROMs through private Room/Identity and the ESP UART v4.

Requires a Linux CUzeBox build with API, debugger, memory tracing and ESP.
Test helpers come from the emulator checkout; no production service is used.
"""
import argparse,hashlib,json,os,re,socket,sqlite3,subprocess,sys,time
from pathlib import Path
from controller8 import kernel_buttons
from emulator_api import Api
from stack_probe import StackProbe
from joust_ram_layout import RamLayout
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('emulator',type=Path);p.add_argument('emulator_source',type=Path)
p.add_argument('--firmware',type=Path,default=ROOT.parents[2]/'uzenet-master')
p.add_argument('--scores',action='store_true',help='Run the real score sidecar and verify authenticated seat submissions')
p.add_argument('--out',type=Path,help='Artifact directory; defaults to a timestamp under default/native/network-room')
p.add_argument('--prediction-test',action='store_true',help='Exercise both local previews and verify RAM/carry isolation at AVR markers')
p.add_argument('--chat-test',action='store_true',help='Receive authenticated chat from the private test emulator sender')
p.add_argument('--steps',type=int,default=260)
p.add_argument('--late-join-step',type=int,default=40)
p.add_argument('--baud',type=int,default=9600,choices=(9600,115200))
p.add_argument('--waiting-join',action='store_true',help='Keep the host in its named lobby until the guest joins')
p.add_argument('--solo-restart-test',action='store_true',help='Exhaust the solo host before admitting a second player')
p.add_argument('--menu-test',action='store_true');p.add_argument('--reentry-test',action='store_true');p.add_argument('--mixed-audio',action='store_true',help='Host SPI samples, guest synth without BL5');p.add_argument('--sample-audio',action='store_true',help='Load the SD sample pack through BL5 while testing both peers');p.add_argument('--trace-room-end',action='store_true',help='Log room-end call sites in a private copy of the test server include');p.add_argument('--guest-boot-delay',type=float,default=0,help='Artificial guest startup delay; host must remain offline at its title');p.add_argument('--build-dir',type=Path,default=ROOT/'default');p.add_argument('--stack-guard',type=int,default=48,choices=range(1,129));args=p.parse_args()
build=args.build_dir.resolve()
sys.path.insert(0,str(args.emulator_source.resolve()/'tools'))
from test_uzenet_room import port
from uzenet_local import LocalNetwork
import uzenet_local
# Older emulator test helpers predate the Room server's audit module. Link the
# current dependency in the private test build; support OpenSSL 1.1 hosts too.
original_run=uzenet_local.run
def build_service(*arguments):
 values=list(arguments)
 if values and values[0]=='cc' and any(str(v).endswith('room-server-local.c') for v in values):
  if args.trace_room_end:
   original=(args.firmware/'custom-firmware/server/un_room.inc').resolve()
   source=original.read_text()
   source=re.sub(r'#include "([^"]+)"',lambda m:'#include "'+str((original.parent/m[1]).resolve())+'"',source)
   source=source.replace('static void ur_room_end(UrRoom *r,uint64_t now) {',
    'static void ur_room_end_debug(UrRoom *r,uint64_t now,unsigned at) {\n'
    '    fprintf(stderr,"JOUST_ROOM_END line=%u age_us=%llu started=%u active=%u claimed=%u peer0_idle_us=%llu\\n",at,(unsigned long long)(now-r->born),r->started,r->active,r->claimed,(unsigned long long)(now-r->peer[0].last_seen));\n')
   source=source.replace('static uint8_t ur_room_bound(', '#define ur_room_end(r,now) ur_room_end_debug(r,now,__LINE__)\nstatic uint8_t ur_room_bound(')
   private=out/'services/un_room_joust_debug.inc';private.write_text(source)
   server=next(Path(v) for v in values if str(v).endswith('room-server-local.c'))
   server.write_text(server.read_text().replace('#include "../custom-firmware/server/un_room.inc"','#include "'+str(private)+'"'))
  audit=(args.firmware/'uzenet-audit/native.c').resolve()
  if not any(Path(v).resolve()==audit for v in values if str(v).endswith('native.c')):
   values.insert(1,str(audit))
  if subprocess.check_output(['openssl','version'],text=True).startswith('OpenSSL 1.'):
   values.insert(1,'-DSSL_get1_peer_certificate=SSL_get_peer_certificate')
 return original_run(*values)
uzenet_local.run=build_service
out=args.out.resolve() if args.out else ROOT/'default/native/network-room'/time.strftime('%Y%m%d-%H%M%S');out.mkdir(parents=True)
chat_file=out/'send-chat.txt';chat_sent=chat_seen=chat_consumed=False
chat_text=b'hello, uzenet. ok? @'
if args.chat_test:assert not chat_file.exists(),'Use a fresh output directory for chat testing'
symbols=subprocess.check_output(['avr-nm','-n',str(build/'JOUST78.elf')],text=True)
sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
layout=RamLayout.from_symbols(sym)
regions=layout.regions
constants={name:int(value,16) for name,value in re.findall(r'#define (\w+) (0x[\dA-F]+)u',(ROOT/'include/joust7800_ram.h').read_text())}
def game_offset(name):
 addr=constants[name]
 return next(offset+addr-base for base,length,offset in regions if base<=addr<base+length)
carry=next(value for name,value in sym.items() if name.startswith('CpuCarryFlag'))
step_pc=sym['joust_network_step_done']//2
ram_size=layout.size
rom=(build/'JOUST78.UZE').read_bytes()
binary=out/'flash.bin';subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(build/'JOUST78.elf'),str(binary)],check=True)
assert rom[512:512+len(binary.read_bytes())]==binary.read_bytes(),'Packaged ROM differs from ELF'
local=LocalNetwork(args.firmware,out/'services',baud=args.baud);apis=[];processes=[];logs=[];stack_probes=[]
seen=[{},{}];steps=[0,0];matched=0;guest_entered=False;join_frame=None;preserved=None;ended=[False,False];line_deviation=0;uart_checks=0;transfer_fields=0
menu_seen=[False,False];back_seen=[False,False];names_seen=[False,False]
waiting_seen=[False,False];waiting_names=[False,False];started_after_wait=[False,False]
reentered=[[False,False],[False,False]]
solo_restart=False
preview_entries=[0,0];preview_hits=[0,0];preview_motion=[0,0]
preview_state=[None,None];preview_pose=[None,None]
if args.prediction_test:
 preview_entry_pc=sym['JoustPreview_Build']//2
 preview_applied_pc=sym['joust_preview_applied']//2
def read(i,name,n=1):return apis[i].memory('SRAM',sym[name],n)
def write_game(i,name,value,slot=0):
 addr=constants[name]+slot;field=layout.field(addr)
 if field:
  offset,shift,mask=field
  old=apis[i].memory('SRAM',sym['ram']+offset,1)[0]
  encoded=3 if value==255 else value
  value=(old&~(mask<<shift))|((encoded&mask)<<shift)
 else:offset=layout.offset(addr)
 apis[i].command(f'WRITE_MEM SRAM {(sym["ram"]+offset)&4095} {value}')
def unbreak(a,pc):
 a.command(f'BREAK CLEAR {pc}');a.command('STEP_INTO');a.wait();a.command(f'BREAK SET {pc}')
try:
 local.start()
 if args.scores:
  database=out/'services/accounts.db'
  with sqlite3.connect(database) as db:
   for uid in (1001,1002):db.execute("INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(?,'scores.submit',?)",(uid,int(time.time())))
  local.launch(['python3','-u',args.firmware/'uzenet-score/server.py'],name='scores',env=dict(os.environ,UZENET_DB_PATH=str(database),UZENET_ROOM_SOCKET=str(Path(local.runtime.name)/'room.sock')))
  for _ in range(100):
   if 'connected to' in (out/'services/scores.log').read_text():break
   time.sleep(.05)
  else:raise RuntimeError('Score sidecar did not connect')
 for i in range(2):
  if i==1:
   assert read(0,'joust_network_phase')[0]==0 and read(0,'joust_frontend_mode')[0]==0,'Host connected before guest boot'
   if args.guest_boot_delay:
    print('Guest boot delay with host offline:',args.guest_boot_delay,flush=True)
    time.sleep(args.guest_boot_delay)
  folder=out/f'player-{i}';folder.mkdir();cart=folder/'JOUST78.UZE';cart.write_bytes(rom)
  config=local.identities[i]['config'];api_port=port()
  if args.sample_audio:
   assert 'joust_audio_enabled' in sym
   assert len(rom)>61952 and rom[61952:61960] in (b'JOUST4\0\2',b'JOUST4\0\3'),'Missing appended audio'
   config=Path(config)
   text=re.sub(r'(?m)^(ResidentBootloader|SpiRamPagesMode|SdTimingPreset)=.*\n?','',config.read_text())
   config.write_text(text+f'\nResidentBootloader={0 if args.mixed_audio and i==1 else 1}\nSpiRamPagesMode=3\nSdTimingPreset=3\n')
  # Saved controller profiles exercise ESP-side character mapping end to end.
  profile=bytearray(100)
  for seat in range(4):profile[seat*25]=255
  name=(b'd3th_add3r' if i==0 else b'b!rd-2')
  profile[0]=len(name);profile[1:1+len(name)]=name
  Path(str(config)+'.uzenet-profiles.bin').write_bytes(profile)
  log=(folder/'emulator.log').open('w');logs.append(log)
  child_env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy')
  if args.chat_test and i==0:child_env['JOUST_TEST_CHAT_FILE']=str(chat_file)
  processes.append(subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--config',str(config),'--api-port',str(api_port),str(cart)],cwd=folder,stdout=log,stderr=log,env=child_env))
  for attempt in range(150):
   try:
    a=Api(api_port,False);a.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);break
   except OSError:time.sleep(.1)
  else:raise RuntimeError('Emulator did not start')
  apis.append(a)
  stack_probes.append(StackProbe(a,sym,args.stack_guard))
  for attempt in range(40):
   a.frames(30+attempt%2)
   if read(i,'joust_native_prepare_stage')[0] in (4,5):break
  else:raise AssertionError('Cartridge did not reach the title')
  a.frames(4+i*40)
  a.command('SCANLINE_PROFILE ENABLE')
  assert read(i,'joust_frontend_mode')[0]==0
  if args.sample_audio:assert read(i,'joust_audio_enabled')==bytes([2 if args.mixed_audio and i==1 else 1]),'Peer backend selection failed'
  a.screenshot(folder/'title.png')
  assert read(i,'joust_title_option')[0]==0,'Console did not boot to the default title option'
 # Boot both consoles before creating a room. A paused host cannot pump ESP
 # traffic while the guest loads SD audio; the server correctly expires it.
 for button in (32,32,8):
  apis[0].command(f'SET_INPUT 0 {kernel_buttons(button)} 8');apis[0].frames(8)
  apis[0].command('SET_INPUT 0 0 8');apis[0].frames(8)
 assert read(0,'joust_title_option')[0]==2,'Title navigation did not select UZENET'
 for a in apis:a.command(f'BREAK SET {step_pc}')
 print('Paired Joust test:',out,flush=True)
 start=time.monotonic()
 for field in range(16000):
  if args.chat_test and matched>=16 and not chat_sent:
   chat_file.write_bytes(chat_text);chat_sent=True
  if args.chat_test and chat_sent:
   footer=read(1,'joust_chat',26)
   if footer[21]&128:
    if not chat_seen:
     packed=int.from_bytes(footer[:21],'little')
     decoded=[(packed>>(6*n))&63 for n in range(len(chat_text))]
     expected=[c-65+23 if 65<=c<=90 else c-48+1 if 48<=c<=57 else {32:0,45:49,60:50,62:51,63:52,44:53,46:54}.get(c,52) for c in chat_text.upper()]
     assert decoded==expected,('Chat glyphs',decoded,expected)
     apis[1].screenshot(out/'chat-visible.png')
    chat_seen=True
   if chat_seen and footer[21]==0 and footer[22]==0:chat_consumed=True
  if not guest_entered and steps[0]>=args.late_join_step:
   state=seen[0][steps[0]]
   assert state[game_offset('PlayerCount')]==0,'Host did not start solo'
   if args.menu_test:assert read(0,'joust_frontend_mode')[0]==3,'Host menu was not open before drop-in'
   for button in (32,32,8):
    apis[1].command(f'SET_INPUT 0 {kernel_buttons(button)} 8');apis[1].frames(8)
    apis[1].command('SET_INPUT 0 0 8');apis[1].frames(8)
   guest_entered=True
   print('Second console entered after solo step',steps[0],flush=True)
  active=[0] if steps[0]>20 and field%128<20 else [0,1]
  for i in active:
   if ended[i] or (i==1 and not guest_entered):continue
   f=steps[i]
   buttons=(12 if i==0 and matched>=args.steps else (64 if i else 128)|(256 if f%12<6 else 0))
   if args.menu_test and i==1 and (20<=f-args.late_join_step<44 or f-args.late_join_step>=args.steps):buttons=0
   if args.menu_test and i==0:
    buttons=128|(256 if f%12<6 else 0)
    offset=f-args.late_join_step
    # Release flap/A while the menu is open: A legitimately selects BACK.
    if -6<=offset<0 or 20<=offset<44:buttons=0
    if -6<=offset<-2 or 20<=offset<24:buttons=8
    elif 28<=offset<32:buttons=32
    elif 36<=offset<40:buttons=1
    elif offset>=args.steps:
     q=offset-args.steps
     buttons=8 if q<4 else 32 if 8<=q<12 else 256 if q>=16 else 0
   if args.reentry_test:
    for seat,at in ((0,args.late_join_step+48),(1,args.late_join_step+68)):
     if at<=f<at+12:buttons=256 if i==seat and at+4<=f<at+8 else 0
   if not args.waiting_join and i==0 and 8<=f<12:buttons=8
   apis[i].commands([f'SET_INPUT 0 {kernel_buttons(buttons)} 4','RUN_FRAMES 2'])
  for i in active:
   if ended[i] or (i==1 and not guest_entered):continue
   a=apis[i];a.wait();hit=a.command('WATCH HIT');assert not hit.get('hit'),('Stack guard overwritten',i,hit)
   phase=read(i,'joust_network_phase')[0]
   if i==1 and phase==16:
    transfer_fields+=1
    if transfer_fields==8:
     a.screenshot(out/'guest-syncing.png')
     esp=a.command('ESP_STATUS');assert not esp['uart_overrun'] and not esp['uart_rx_error_flags'],esp
     for row in a.command('SCANLINE_PROFILE ROWS 20 184')['rows']:
      if row['valid'] and row['line_cycles']:line_deviation=max(line_deviation,abs(row['line_cycles']-1820))
     assert line_deviation<=6,('Snapshot transfer changed scanline timing',line_deviation)
     uart_checks+=1
   if i==0 and phase==15 and join_frame is None:
    join_frame=steps[0];before=seen[0][join_frame];after=read(0,'ram',ram_size)
    names=('Level','P0Lives')
    assert all(before[game_offset(n)]==after[game_offset(n)] for n in names),'Joining reset host progress'
    score=game_offset('P0Score');assert before[score:score+3]==after[score:score+3],'Joining reset host score'
    assert after[game_offset('PlayerCount')]==1 and after[game_offset('P1Lives')]==4
    preserved=True;print('Frozen join boundary:',join_frame,flush=True)
   pc=a.command('READ_REGS')['pc']&65535
   if args.prediction_test and pc==preview_entry_pc:
    registers=a.command('READ_REGS')['regs']
    preview_pose[i]=(registers[24]|(registers[25]<<8))&4095
    preview_state[i]=read(i,'ram',ram_size)+a.memory('SRAM',carry,1)
    preview_entries[i]+=1;unbreak(a,pc)
   elif args.prediction_test and pc==preview_applied_pc:
    current=read(i,'ram',ram_size)+a.memory('SRAM',carry,1)
    assert current==preview_state[i],('Preview mutated shared RAM/carry',i)
    pose=a.memory('SRAM',preview_pose[i],5)
    assert pose[0]==i,('Preview used the remote seat',i,list(pose))
    confirmed=(current[game_offset('GameObjectXCoordHi')+i],current[game_offset('GameObjectYCoordHi')+i])
    if tuple(pose[1:3])!=confirmed:preview_motion[i]+=1
    preview_hits[i]+=1;unbreak(a,pc)
   elif pc==step_pc:
    f=int.from_bytes(read(i,'joust_network_frame',2),'little');steps[i]=f
    if args.prediction_test and f==args.late_join_step+8:
     # The ordinary fixture kills/re-enters seats before their spawn protection
     # ends. Give both peers the same safe mounted birds to exercise prediction.
     for seat,x in ((0,0x90),(1,0x48)):
      for name,value in (('GameObjectState',4),('GameObjectAlive',1),('ObjectBirdLevelAndType',3),
                         ('GameObjectXCoordHi',x),('GameObjectYCoordHi',0x20),('GameObjectXCoordLo',0),
                         ('GameObjectYCoordLo',0),('GameObjectXVelocity',0),('GameObjectYVelocityLo',0),
                         ('GameObjectYVelocityHi',0),('GameObjectInAir',1),('GameObjectSkidDirection',0),
                         ('P0LastFire',128),('P0CurrentFire',128),('P0FireDebounce',128)):
       write_game(i,name,value,seat)
     a.command(f'BREAK SET {preview_entry_pc}');a.command(f'BREAK SET {preview_applied_pc}')
    if args.solo_restart_test and i==0:
     if f in (18,22):
      values=(('Level',4),('LevelBCD',5),('P0Lives',0)) if f==18 else (('P0Lives',255),('GameActiveFlag',1),('GameEndDelayTimer',2))
      for name,value in values:a.command(f'WRITE_MEM SRAM {(sym["ram"]+game_offset(name))&4095} {value}')
      if f==18:a.command(f'WRITE_MEM SRAM {(sym["ram"]+game_offset("P0Score"))&4095} 0 1 0')
     if f in (21,27):
      snapshot=read(i,'ram',ram_size)
      assert read(i,'joust_frontend_mode')[0]==2,'Solo game left its room'
      if f==21:assert snapshot[game_offset('Level')]==4 and snapshot[game_offset('P0Lives')]==0,'Last remaining life restarted the wave'
      else:
       assert snapshot[game_offset('Level')]==0 and snapshot[game_offset('LevelBCD')]==1,'Solo game did not restart at wave 1'
       assert snapshot[game_offset('P0Lives')]==4 and snapshot[game_offset('PlayerCount')]==0
       at=game_offset('P0Score');assert snapshot[at:at+3]==bytes(3),'Solo score did not reset'
       solo_restart=True
       print('Solo game over restarted at wave 1 without leaving the room',flush=True)
    if args.reentry_test:
     for seat,at in ((0,args.late_join_step+48),(1,args.late_join_step+68)):
      if f==at:
       a.command(f'WRITE_MEM SRAM {(sym["ram"]+game_offset("Level"))&4095} 4')
       for name,value in ((f'P{seat}Lives',255),('GameObjectState',0),('GameObjectAlive',0)):
        write_game(i,name,value,seat if name.startswith('GameObject') else 0)
       score=game_offset(f'P{seat}Score');a.command(f'WRITE_MEM SRAM {(sym["ram"]+score)&4095} 153 153 153')
      if f==at+12:
       state=read(i,'ram',ram_size)
       assert state[game_offset(f'P{seat}Lives')]==4,('Seat did not re-enter',i,seat,f)
       assert state[game_offset('Level')]!=0,('Two-player death restarted the wave',i,seat,f)
       score=game_offset(f'P{seat}Score');assert state[score:score+3]==bytes(3),('Score not reset',i,seat)
       reentered[i][seat]=True
    state=read(i,'ram',ram_size)+a.memory('SRAM',carry,1);seen[i][f]=state
    if args.waiting_join:
     mode=read(i,'joust_frontend_mode')[0]
     timer=state[game_offset('MenuJoyDebounceTimer')]
     if state[game_offset('PlayerCount')]==0:
      assert mode==7 and timer==255,('Solo lobby advanced without START',mode,timer)
     elif mode==7:
      waiting_seen[i]=True
      assert 0<timer<=60,('Invalid lobby countdown',i,f,timer)
      cached=a.memory('SRAM',sym['sprites']+38*4-16,16)
      if cached==b'D3TH_ADDB!RD-2  ':waiting_names[i]=True
      if timer==30:a.screenshot(out/f'player-{i}-waiting.png')
     elif mode==2:
      assert timer==0,('Gameplay started before countdown ended',i,f,timer)
      started_after_wait[i]=True
    if args.menu_test:
     mode=read(i,'joust_frontend_mode')[0]
     if args.late_join_step+24<=f<args.late_join_step+36 and mode==3:
      menu_seen[i]=True;a.screenshot(out/f'player-{i}-menu.png')
      cached=a.memory('SRAM',sym['sprites']+38*4-16,16)
      if cached==b'D3TH_ADDB!RD-2  ':names_seen[i]=True
     if args.late_join_step+40<=f<args.late_join_step+args.steps and mode==2:back_seen[i]=True
    if f in seen[i^1]:
     other=seen[i^1].pop(f);current=seen[i].pop(f)
     assert current==other,('Game state diverged',f,[(n,x,y) for n,(x,y) in enumerate(zip(current,other)) if x!=y][:16],[(steps[k],read(k,'joust_frontend_mode')[0],read(k,'joust_network_phase')[0]) for k in range(2)])
     matched+=1
     if matched%64==0:
      print('Matching completed states:',matched,flush=True)
      for peer in apis:
       esp=peer.command('ESP_STATUS');assert not esp['uart_overrun'] and not esp['uart_rx_error_flags'],esp
       rows=peer.command('SCANLINE_PROFILE ROWS 20 184')['rows']
       for row in rows:
        # The debugger can pause inside the current row before its closing
        # edge. Its instruction counters are valid but length is still zero.
        if row['valid'] and row['line_cycles']:
         line_deviation=max(line_deviation,abs(row['line_cycles']-1820))
       uart_checks+=1
      assert line_deviation<=6,('UART changed scanline timing',line_deviation)
    if f==100:a.screenshot(out/f'player-{i}-game.png')
    unbreak(a,pc)
   elif read(i,'joust_frontend_mode')[0]==4:
    net_symbol=next(n for n in sym if n.startswith('net.lto_priv.') or n=='net')
    (out/f'failure-{i}-sram.bin').write_bytes(a.memory('SRAM',0,4096))
    (out/f'failure-{i}-state.json').write_text(json.dumps(dict(cpu=a.command('READ_REGS'),state=a.command('GET_STATE'),io=a.memory('IO',0,256).hex(),esp=a.command('ESP_STATUS')),indent=2)+'\n')
    raise AssertionError(('Network error',i,steps,read(i,'joust_network_phase')[0],read(i,net_symbol,54).hex(),a.command('ESP_STATUS')))
   if steps[i]>=args.steps+args.late_join_step and read(i,'joust_frontend_mode')[0]==0 and read(i,'joust_network_phase')[0]==0:ended[i]=True
  if all(ended):break
  if time.monotonic()-start>600:raise TimeoutError(('Paired test stalled',steps))
 assert matched>=args.steps and all(ended) and preserved,(matched,steps,ended)
 if args.chat_test:assert chat_sent and chat_seen and chat_consumed,(chat_sent,chat_seen,chat_consumed)
 if args.menu_test:assert all(menu_seen) and all(back_seen) and all(names_seen),(menu_seen,back_seen,names_seen)
 if args.reentry_test:assert all(all(seats) for seats in reentered),reentered
 if args.solo_restart_test:assert solo_restart
 if args.waiting_join:assert all(waiting_seen) and all(waiting_names) and all(started_after_wait),(waiting_seen,waiting_names,started_after_wait)
 if args.prediction_test:assert all(preview_hits) and all(preview_motion),(preview_entries,preview_hits,preview_motion)
 result=dict(late_join_frame=join_frame,host_progress_preserved=preserved,transfer_fields=transfer_fields,matched_states=matched,steps=steps,quit=ended,stack_guard=48,video_hz=60,uart_checks=uart_checks,uart_errors=0,max_line_cycle_deviation=line_deviation,hardware_tested=False,rom_sha256=hashlib.sha256(rom).hexdigest())
 if args.chat_test:result.update(authenticated_chat_received=True,chat_glyphs_verified=True,chat_final_next_consumed=True,chat_bytes=len(chat_text))
 if args.scores:
  with sqlite3.connect(database) as db:
   scores=db.execute("SELECT user_id,board_id,score FROM highscores WHERE room_rom_id='JOUST780' ORDER BY user_id,board_id,score").fetchall()
  assert {row[0] for row in scores}=={1001,1002},scores
  assert all(16<=row[1]<=23 for row in scores),scores
  result['authenticated_scores']=scores
 if args.sample_audio:result['audio_backends']=[1,2] if args.mixed_audio else [1,1]
 result['both_consoles_booted_before_connect']=True
 if args.guest_boot_delay:result['guest_boot_delay_seconds']=args.guest_boot_delay
 if args.solo_restart_test:result['solo_game_over_restart']=True
 if args.waiting_join:result.update(named_waiting_lobby=waiting_names,countdown_completed=started_after_wait)
 if args.menu_test:result.update(back_quit_menu=True,both_seat_menu=menu_seen,both_seat_back=back_seen,paused_host_dropin=True,mapped_names=names_seen)
 if args.reentry_test:result['both_seat_reentry']=reentered
 if args.prediction_test:result.update(prediction_entries=preview_entries,prediction_steps=preview_hits,prediction_moving_steps=preview_motion,prediction_shared_state_unchanged=True)
 result['stack_probes']=[probe.result() for probe in stack_probes]
 result['stack_guard']=args.stack_guard
 (out/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(result)
finally:
 for a in apis:
  try:a.close()
  except OSError:pass
 for process in processes:
  if process.poll() is None:
   process.terminate()
   try:process.wait(timeout=3)
   except subprocess.TimeoutExpired:process.kill()
 for log in logs:log.close()
 local.stop()
