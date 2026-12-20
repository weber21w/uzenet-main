"""Two real CUzeBox processes connected by localhost TCP serial (no input proxy)."""
from pathlib import Path
import os,sys,json,socket,subprocess,shutil,time,hashlib,re
from emulator_api import Api
UZENET=os.environ.get('WOLF_UZENET_TEST')=='1'
LIVE=os.environ.get('WOLF_UZENET_LIVE')=='1'
PROFILED=bool(os.environ.get('WOLF_UZENET_PROFILES'))
R=Path(__file__).resolve().parents[1];O=R/'build/adpcm';D=O/('uzenet-live-check' if LIVE else 'uzenet-check' if UZENET else 'link-check');D.mkdir(exist_ok=True)
S={p[-1].split('.lto_priv')[0]:int(p[0],16) for line in (O/'Wolfenduino.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
L=json.loads((O/'emulator_layout.json').read_text())
EMU=Path(os.environ.get('CUZEBOX','C:/uzebox-master/demos/SFA2/build/audio-fifo/cuzebox.exe'))
def port():
 with socket.socket() as s:s.bind(('127.0.0.1',0));return s.getsockname()[1]
assert (R/'default/Wolfenduino.uze').read_bytes()[512:]==(O/'Wolfenduino.bin').read_bytes(), 'ROM/symbol build mismatch'
ports=[port(),port()];linkport=port();apis=[];procs=[];logs=[];report={'passed':False,'rom_sha256':hashlib.sha256((R/'default/Wolfenduino.uze').read_bytes()[512:]).hexdigest()}
def rd(i,name,n=1):return int.from_bytes(apis[i].memory('SRAM',S[name],n),'little')
def erd(i,off,n=1):return int.from_bytes(apis[i].memory('SRAM',S['engine']+off,n),'little')
def write(i,off,data):apis[i].command(f'WRITE_MEM SRAM {(S["engine"]+off)&4095} '+' '.join(map(str,data)))
def frames(n):
 for a in apis:a.command(f'RUN_FRAMES {n}')
 for a in apis:a.wait()
def status():return [dict(state=erd(i,L['state']),net=rd(i,'networkState'),phase=rd(i,'networkPhase'),error=rd(i,'networkError'),tick=rd(i,'networkFrame',2),slot=rd(i,'networkLocalPlayerId')) for i in range(2)]
def check():
 for i in range(2):
  for name,n in [('WolfAudio_error',1),('WolfSpi_faultCode',1),('audio_music_underruns',1),('audio_sfx_underruns',2),('networkError',1)]:assert rd(i,name,n)==0,(i,name,rd(i,name,n),status())
def checkpoint():
 # Stop after complete simulation/render iterations, then align lockstep ticks.
 for a in apis:a.command(f'RUN_TO {S["WolfProfile_scene_end"]//2}')
 for a in apis:a.wait()
 for a in apis:a.command(f'RUN_TO {S["WolfProfile_frame_begin"]//2}')
 for a in apis:a.wait()
 for attempt in range(8):
  ticks=[rd(i,'networkFrame',2) for i in range(2)]
  if ticks[0]==ticks[1]:break
  i=0 if ticks[0]<ticks[1] else 1;a=apis[i]
  a.command(f'RUN_TO {S["WolfProfile_scene_end"]//2}');a.wait()
  a.command(f'RUN_TO {S["WolfProfile_frame_begin"]//2}');a.wait()
 else:raise AssertionError(('Cannot align peer ticks',status()))
 states=[]
 for i,a in enumerate(apis):
  players=[a.memory('SRAM',S['engine']+L[k],23) for k in ('player','remote_player')]
  if rd(i,'networkLocalPlayerId'):players.reverse()
  states.append(b''.join(players)+a.memory('SPIRAM',0x4000,0x5000))
 report.setdefault('state_checks',[]).append({'tick':ticks[0],'hashes':[hashlib.sha256(v).hexdigest() for v in states]})
 if states[0]!=states[1]:
  for i,data in enumerate(states):(D/f'desync-{i}.bin').write_bytes(data)
  raise AssertionError(('Simulation differs at tick',ticks[0],[(i,a,b) for i,(a,b) in enumerate(zip(*states)) if a!=b][:20]))
 check()
def press(mask):
 for a in apis:a.command(f'SET_INPUT 0 {mask} 8')
 frames(30)
try:
 for i in range(2):
  d=D/str(i);d.mkdir(exist_ok=True)
  pak=d/'WOLF3D.PAK'
  if pak.exists():pak.unlink()
  bundle=d/'WOLFEX.UZE'
  if bundle.exists():bundle.unlink()
  os.link(R/'default/WOLFEX.UZE',bundle)
  (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={ports[i]}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=1\nAudioMasterVolume=0\nSpiRamPagesMode=8\nSerialRoute={1 if UZENET else 5}\nEspEmulationModel=1\nTcpSerialHost="127.0.0.1"\nTcpSerialPort="{linkport}"\nTcpSerialMode={1 if i==0 else 0}\nTcpSerialAutoReconnect=1\n')
  if UZENET:
   baud=os.environ.get('WOLF_UZENET_BAUDS','9600,9600').split(',')[i]
   with (d/'config.cfg').open('a') as cfg:cfg.write(f'Baud="{baud}"\nWifiMode="1"\nWifiName="UzenetTest"\nWifiPass="test"\n')
   if PROFILED:
    assert UZENET
    profile=Path(os.environ['WOLF_UZENET_PROFILES'])/f'player-{i+1}'/'config.cfg'
    settings=[line for line in profile.read_text().splitlines() if line.startswith(('Ssl','EspAtTranslink','EspAtFirmwareProfile'))]
    assert 'SslAuthMode0="3"' in settings, 'Live test must verify TLS and use a client certificate'
    with (d/'config.cfg').open('a') as cfg:cfg.write('\n'.join(settings)+'\n')
  startup=None
  if os.name=='nt':
   startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
  log=(d/'emulator.log').open('w');logs.append(log)
  procs.append(subprocess.Popen([str(EMU),*(['--headless','--paused','--api-port',str(ports[i])] if os.name!='nt' else []),'--config',str(d/'config.cfg'),str(d/'WOLFEX.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log))
  for retry in range(100):
   try:a=Api(ports[i]);break
   except OSError:time.sleep(.1)
  apis.append(a);a.command('LOAD_ROM WAIT '+str(d/'WOLFEX.UZE'))
  a.command(f'RUN_TO {S["main"]//2}');a.wait()
  end=S['_end']&65535;sp=a.command('READ_REGS')['sp']
  a.command(f'WRITE_MEM SRAM {end&4095} '+' '.join(['165']*(sp-end+1)))
  if UZENET:
   for command in ('ESP_MODEL 1','AT_FIRMWARE 2','ROUTE 1'):a.command('SERIAL_SET '+command)
   a.command('SERIAL_TRACE ON')
  else:
   for command in ('TCP_HOST 127.0.0.1',f'TCP_PORT {linkport}',f'TCP_MODE {1 if i==0 else 0}','TCP_AUTORECONNECT 1','ROUTE 5'):a.command('SERIAL_SET '+command)
  assert a.command('SERIAL_STATUS')['route']==(1 if UZENET else 5)
 frames(800);check()
 # The ROM hint is applied once more after the bootloader finishes.
 for a in apis:a.command('SERIAL_SET ROUTE '+('1' if UZENET else '5'))
 # Independent power-on/menu timing, as with two physical consoles.
 apis[1].frames(17)
 report['serial']=[a.command('SERIAL_STATUS') for a in apis]
 print('Boot:',status(),flush=True)
 press(8) # NEW GAME
 for i in range(2):
  if UZENET and not PROFILED:
   # Isolated emulator EEPROM: local host and synthetic fixture identities.
   for address,data in ((32,b'\x01\x10'+b'127.0.0.1\0'.ljust(30,b'\0')),(64,b'\x02\x10'+f'{i+1:08d}'.encode().ljust(30,b'\0'))):
    apis[i].command(f'WRITE_MEM EEPROM {address} '+' '.join(map(str,data)))
  write(i,L['menu']+2,[2 if UZENET else 1]) # Ordinary transport menu callback
 press(8);press(8) # skill -> connect
 for batch in range(30):
  frames(600 if LIVE else 120);check();print('Connect:',status(),flush=True)
  if UZENET:
   print('UzeNet:',[list(a.memory('SRAM',S['Network_workspace'],12)) for a in apis],flush=True)
   for a in apis:a.command('SERIAL_TRACE EXPORT COOKED')
  if batch==2 and not UZENET:
   serial=[a.command('SERIAL_STATUS') for a in apis]
   if all(r['tcp_state']==2 and r['tcp_diag']['socket_tx']==0 for r in serial):
    raise AssertionError('TCP connected but no UART bytes transmitted after six seconds')
  if all(erd(i,L['state'])==4 and rd(i,'networkState')==2 for i in range(2)):break
 else:raise AssertionError(('No linked gameplay',status()))
 assert {rd(i,'networkLocalPlayerId') for i in range(2)}=={0,1}
 assert rd(0,'networkSeed',2)==rd(1,'networkSeed',2)
 report['connected']=status();report['seed']=rd(0,'networkSeed',2)
 report['canonical_spawn_positions']=[]
 for i,a in enumerate(apis):
  players=[list(a.memory('SRAM',S['engine']+L[k],4)) for k in ('player','remote_player')]
  if rd(i,'networkLocalPlayerId'):players.reverse()
  report['canonical_spawn_positions'].append(players)
 assert report['canonical_spawn_positions'][0]==report['canonical_spawn_positions'][1], 'Peers disagree on canonical spawn positions'
 for i,a in enumerate(apis):a.screenshot(D/f'player-{i}.png')
 frames(120);checkpoint()
 report['input_latency_fields']=[]
 report['view_latency_fields']=[]
 for trial in range(3):
  direction=erd(0,L['player']+L['direction'])
  view=erd(0,L['view_rot_sin'],2);view_latency=None;confirmed_latency=None
  apis[0].command('SET_INPUT 0 128 120') # SNES Right
  for elapsed in range(2,122,2):
   frames(2)
   if view_latency is None and erd(0,L['view_rot_sin'],2)!=view:view_latency=elapsed
   if confirmed_latency is None and erd(0,L['player']+L['direction'])!=direction:confirmed_latency=elapsed
   if view_latency is not None and confirmed_latency is not None:break
  else:raise AssertionError(('Turn input was not applied',status()))
  report['input_latency_fields'].append(confirmed_latency)
  report['view_latency_fields'].append(view_latency)
  if UZENET:assert view_latency<confirmed_latency,('Preview was not earlier than confirmed motion',view_latency,confirmed_latency)
  apis[0].command('CLEAR_INPUT 0');frames(120);checkpoint()
 print('Input latency (60 Hz fields):',report['input_latency_fields'],flush=True)
 for batch in range(10):
  previous=[rd(i,'networkFrame',2) for i in range(2)]
  for i,a in enumerate(apis):a.command(f'SET_INPUT 0 {17 if (batch+i)%3==0 else 129 if i else 1} 120')
  frames(120);check();checkpoint();print('Play:',status(),flush=True)
  assert all(rd(i,'networkFrame',2)>previous[i] for i in range(2)), ('Gameplay stalled',status())
 report['after_play']=status()
 for a in apis:a.command('CLEAR_INPUT 0')
 frames(120)
 checkpoint()
 # Kill either canonical player, then both, on both peers at an agreed tick.
 # The surviving player and world progress must survive every respawn.
 report['respawns']=[]
 for victims in ((0,), (1,), (0,1)):
  checkpoint()
  before=status();survivors=[]
  for i,a in enumerate(apis):
   slots=[L['player'],L['remote_player']]
   if rd(i,'networkLocalPlayerId'):slots.reverse()
   survivors.append({slot:a.memory('SRAM',S['engine']+off,5) for slot,off in enumerate(slots) if slot not in victims})
   for slot in victims:
    off=slots[slot]
    write(i,off+L['hp'],[0]);write(i,off+L['weapon']+3,[0])
    write(i,off+12,[71]) # accumulated kills; a level reload clears this
    write(i,off+17,[48]) # both already collected keys
  for batch in range(20):
   frames(12);check()
   assert all(erd(i,L['state'])==4 for i in range(2)), ('Death left gameplay',status())
   if all(erd(i,L['player']+L['hp']) and erd(i,L['remote_player']+L['hp']) for i in range(2)):break
  else:raise AssertionError(('Co-op respawn did not finish',victims,status()))
  checkpoint()
  for i,a in enumerate(apis):
   slots=[L['player'],L['remote_player']]
   if rd(i,'networkLocalPlayerId'):slots.reverse()
   assert rd(i,'networkFrame',2)>before[i]['tick'], 'Network sequence restarted'
   for slot,off in enumerate(slots):
    if slot in victims:
     assert list(a.memory('SRAM',S['engine']+off,4))==report['canonical_spawn_positions'][i][slot]
     assert erd(i,off+12)==71 and erd(i,off+17)&48==48, 'Progress or keys were lost'
    else:assert a.memory('SRAM',S['engine']+off,5)==survivors[i][slot], 'Survivor was moved'
  report['respawns'].append({'victims':victims,'status':status()})
 checkpoint()
 # Inject the shared completion event to exercise menus/loading/ready barriers.
 for i in range(2):
  write(i,L['state']+7,[0]);write(i,L['state'],[8])
 frames(60);check()
 assert all(erd(i,L['state'])==1 for i in range(2))
 if UZENET and os.environ.get('WOLF_UZENET_STAGGER')=='1':
  for _ in range(2):
   apis[0].command('SET_INPUT 0 8 8');frames(30)
  frames(600);check()
  report['staggered_results']=status()
  assert erd(0,L['state'])==4 and erd(1,L['state'])==1
  for _ in range(2):
   apis[1].command('SET_INPUT 0 8 8');frames(30)
 else:
  press(8);press(8)
 for batch in range(30):
  frames(120);check()
  if all(erd(i,L['state'])==4 and erd(i,L['map']+L['level'])==1 and rd(i,'networkFrame',2)>5 for i in range(2)):break
 else:raise AssertionError(('Next floor did not start',status()))
 checkpoint();report['next_floor']=status()
 report['level_transition_method']='shared completion event injected; normal menu inputs and loading barriers'

 report['tcp']=[a.command('TCP_DIAG STATUS') for a in apis]
 if UZENET:
  for a in apis:
   esp=a.command('ESP_STATUS')
   assert esp['baud_rate']==115200 and esp['uart_overrun']==0 and esp['uart_rx_error_flags']==0,esp
  report['transport']='UART v4; authenticated UDP direct with relay fallback'
  report['boot_bauds']=list(map(int,os.environ.get('WOLF_UZENET_BAUDS','9600,9600').split(',')))
  report['runtime_baud']=115200
 report['passed']=True
finally:
 try:
  report['final']=status() if len(apis)==2 else []
  report['serial_final']=[a.command('SERIAL_STATUS') for a in apis]
  if UZENET:
   report['esp']=[a.command('ESP_STATUS') for a in apis]
   report['runtime']=[list(a.memory('SRAM',S['Network_workspace'],80)) for a in apis]
   for a in apis:a.command('SERIAL_TRACE EXPORT COOKED')
  report['uart_queues']=[{n:rd(i,n) for n in ('uart_tx_head','uart_tx_tail','uart_rx_head','uart_rx_tail')} for i in range(len(apis))]
  report['stack_untouched_bytes']=[]
  for a in apis:
   low=a.memory('SRAM',S['_end'],4096-(S['_end']&4095))
   report['stack_untouched_bytes'].append(next((i for i,b in enumerate(low) if b!=165),len(low)))
 except Exception as e:report['diagnostic_error']=str(e)
 report['server']='uzenet.us' if LIVE else 'localhost'
 (O/('uzenet-live-checks.json' if LIVE else 'uzenet-emulator-checks.json' if UZENET else 'link-emulator-checks.json')).write_text(json.dumps(report,indent=2)+'\n')
 for a in apis:
  try:a.command('QUIT');a.close()
  except Exception:pass
 for p in procs:
  try:p.wait(timeout=5)
  except subprocess.TimeoutExpired:p.terminate();p.wait()
 for log in logs:log.close()
 if UZENET:
  report['udp_routes']=[]
  for i in range(2):
   rows=re.findall(r'WOLF_UDP state=(\d+) error=(\d+) direct=(\d+) frame=(\d+) relay_tx=(\d+) peer_tx=(\d+) peer_rx=(\d+)',(D/str(i)/'emulator.log').read_text())
   report['udp_routes'].append(dict(zip(('state','error','direct','frame','relay_tx','peer_tx','peer_rx'),map(int,rows[-1]))) if rows else {})
  (O/('uzenet-live-checks.json' if LIVE else 'uzenet-emulator-checks.json')).write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps(report,indent=2),flush=True)
