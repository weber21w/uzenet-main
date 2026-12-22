"""Two actual Joust ROMs through private Room/Identity and the ESP UART v4.

Requires a Linux CUzeBox build with API, debugger, memory tracing and ESP.
Test helpers come from the emulator checkout; no production service is used.
"""
import argparse,hashlib,json,os,re,socket,subprocess,sys,time
from pathlib import Path
from emulator_api import Api
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('emulator',type=Path);p.add_argument('emulator_source',type=Path)
p.add_argument('--firmware',type=Path,default=ROOT.parents[2]/'uzenet-master')
p.add_argument('--steps',type=int,default=260)
p.add_argument('--late-join-step',type=int,default=40)
p.add_argument('--baud',type=int,default=9600,choices=(9600,115200))
p.add_argument('--menu-test',action='store_true');args=p.parse_args()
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
  if not any(str(v).endswith('uzenet-audit/native.c') for v in values):
   values.insert(1,str(args.firmware/'uzenet-audit/native.c'))
  if subprocess.check_output(['openssl','version'],text=True).startswith('OpenSSL 1.'):
   values.insert(1,'-DSSL_get1_peer_certificate=SSL_get_peer_certificate')
 return original_run(*values)
uzenet_local.run=build_service
out=ROOT/'default/native/network-room'/time.strftime('%Y%m%d-%H%M%S');out.mkdir(parents=True)
symbols=subprocess.check_output(['avr-nm','-n',str(ROOT/'default/JOUST78.elf')],text=True)
sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
regions=[tuple(int(v,0) for v in row) for row in re.findall(r'X\((0x[\dA-F]+)u, (0x[\dA-F]+)u, (\d+)u\)',(ROOT/'include/joust7800_ram_layout.h').read_text())]
constants={name:int(value,16) for name,value in re.findall(r'#define (\w+) (0x[\dA-F]+)u',(ROOT/'include/joust7800_ram.h').read_text())}
def game_offset(name):
 addr=constants[name]
 return next(offset+addr-base for base,length,offset in regions if base<=addr<base+length)
carry=next(value for name,value in sym.items() if name.startswith('CpuCarryFlag'))
step_pc=sym['joust_network_step_done']//2
ram_size=1213
rom=(ROOT/'default/JOUST78.UZE').read_bytes()
binary=out/'flash.bin';subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(ROOT/'default/JOUST78.elf'),str(binary)],check=True)
assert rom[512:]==binary.read_bytes(),'Packaged ROM differs from ELF'
local=LocalNetwork(args.firmware,out/'services',baud=args.baud);apis=[];processes=[];logs=[]
seen=[{},{}];steps=[0,0];matched=0;guest_entered=False;join_frame=None;preserved=None;ended=[False,False];line_deviation=0;uart_checks=0;transfer_fields=0
menu_seen=[False,False];back_seen=[False,False];names_seen=[False,False]
def read(i,name,n=1):return apis[i].memory('SRAM',sym[name],n)
def unbreak(a,pc):
 a.command(f'BREAK CLEAR {pc}');a.command('STEP_INTO');a.wait();a.command(f'BREAK SET {pc}')
try:
 local.start()
 for i in range(2):
  folder=out/f'player-{i}';folder.mkdir();cart=folder/'JOUST78.UZE';cart.write_bytes(rom)
  config=local.identities[i]['config'];api_port=port()
  # Saved controller profiles exercise ESP-side character mapping end to end.
  profile=bytearray(100)
  for seat in range(4):profile[seat*25]=255
  name=(b'd3th_add3r' if i==0 else b'b!rd-2')
  profile[0]=len(name);profile[1:1+len(name)]=name
  Path(str(config)+'.uzenet-profiles.bin').write_bytes(profile)
  log=(folder/'emulator.log').open('w');logs.append(log)
  processes.append(subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--config',str(config),'--api-port',str(api_port),str(cart)],cwd=folder,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy')))
  for attempt in range(150):
   try:
    a=Api(api_port,False);a.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);break
   except OSError:time.sleep(.1)
  else:raise RuntimeError('Emulator did not start')
  apis.append(a)
  for attempt in range(40):
   a.frames(30+attempt%2)
   if read(i,'joust_native_prepare_stage')[0] in (4,5):break
  else:raise AssertionError('Cartridge did not reach the title')
  a.frames(4+i*40)
  a.command('SCANLINE_PROFILE ENABLE')
  assert read(i,'joust_frontend_mode')[0]==0
  a.screenshot(folder/'title.png')
  guard=sym['_end']&4095
  a.command(f'WATCH SET 0 SRAM W {guard} {min(4095,guard+47)}')
  if guard+47>4095:a.command(f'WATCH SET 1 SRAM W 0 {(guard+47)&4095}')
  for button in ((32,32,8) if i==0 else ()):
   a.command(f'SET_INPUT 0 {button} 8');a.frames(8);a.command('SET_INPUT 0 0 8');a.frames(8)
  assert read(i,'joust_title_option')[0]==(2 if i==0 else 0),'Title navigation did not select UZENET'
  a.command(f'BREAK SET {step_pc}')
 print('Paired Joust test:',out,flush=True)
 start=time.monotonic()
 for field in range(16000):
  if not guest_entered and steps[0]>=args.late_join_step:
   state=seen[0][steps[0]]
   assert state[game_offset('PlayerCount')]==0,'Host did not start solo'
   if args.menu_test:assert read(0,'joust_frontend_mode')[0]==3,'Host menu was not open before drop-in'
   for button in (32,32,8):
    apis[1].command(f'SET_INPUT 0 {button} 8');apis[1].frames(8)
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
   apis[i].commands([f'SET_INPUT 0 {buttons} 4','RUN_FRAMES 2'])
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
   if pc==step_pc:
    f=int.from_bytes(read(i,'joust_network_frame',2),'little');steps[i]=f
    state=read(i,'ram',ram_size)+a.memory('SRAM',carry,1);seen[i][f]=state
    if args.menu_test:
     mode=read(i,'joust_frontend_mode')[0]
     if args.late_join_step+24<=f<args.late_join_step+36 and mode==3:
      menu_seen[i]=True;a.screenshot(out/f'player-{i}-menu.png')
      cached=a.memory('SRAM',sym['sprites']+38*4-16,16)
      if cached==b'D3TH ADDB RD 2  ':names_seen[i]=True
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
    raise AssertionError(('Network error',i,steps,read(i,'joust_network_phase')[0],read(i,net_symbol,54).hex(),a.command('ESP_STATUS')))
   if steps[i]>=args.steps+args.late_join_step and read(i,'joust_frontend_mode')[0]==0 and read(i,'joust_network_phase')[0]==0:ended[i]=True
  if all(ended):break
  if time.monotonic()-start>600:raise TimeoutError(('Paired test stalled',steps))
 assert matched>=args.steps and all(ended) and preserved,(matched,steps,ended)
 if args.menu_test:assert all(menu_seen) and all(back_seen) and all(names_seen),(menu_seen,back_seen,names_seen)
 result=dict(late_join_frame=join_frame,host_progress_preserved=preserved,transfer_fields=transfer_fields,matched_states=matched,steps=steps,quit=ended,stack_guard=48,video_hz=60,uart_checks=uart_checks,uart_errors=0,max_line_cycle_deviation=line_deviation,hardware_tested=False,rom_sha256=hashlib.sha256(rom).hexdigest())
 if args.menu_test:result.update(back_quit_menu=True,both_seat_menu=menu_seen,both_seat_back=back_seen,paused_host_dropin=True,mapped_names=names_seen)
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
