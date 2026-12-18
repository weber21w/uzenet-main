#!/usr/bin/env python3
"""Two real emulator instances against a configured Room TLS/UDP service.
Requires two separate already-provisioned player configurations. Never reads
private-key contents; only certificate paths are passed to the emulator.
"""
import argparse,hashlib,json,os,re,socket,struct,subprocess,sys,time
from pathlib import Path
R=Path(__file__).resolve().parents[1]
U=R.parents[2]/'uzebox-master'
sys.path.insert(0,str(U/'demos/SFA2/tools'))
from emulator_api import Api
ap=argparse.ArgumentParser()
ap.add_argument('--config',type=Path,nargs=2,required=True)
ap.add_argument('--emulator',type=Path,default=R.parents[2]/'cuzebox-dev-green-led/cuzebox-ex-main/cuzebox')
ap.add_argument('--timeout',type=int,default=900)
args=ap.parse_args()
D=R/'default/live-test'/time.strftime('%Y%m%d-%H%M%S');D.mkdir(parents=True)
rom=R/'default/MegatrisNet.uze';elf=rom.with_suffix('.elf')
def run(*argv): return subprocess.check_output(list(map(str,argv)),text=True,cwd=R)
sym={v[-1]:int(v[0],16) for line in run('avr-nm',elf).splitlines() if len(v:=line.split())==3}
sym.update({k.split('.lto_priv.')[0]:v for k,v in list(sym.items()) if '.lto_priv.' in k})
F=R.parents[1]/'custom-firmware'
expr=['offsetof(union MT_Storage,online.transport)','offsetof(union MT_Storage,online.play)',
      'offsetof(MT_Network,phase)','offsetof(MT_Network,serial.phase)',
      'offsetof(MT_Netplay,local_tick)','offsetof(MT_Netplay,state)',
      'offsetof(MT_Netplay,role)','offsetof(MT_Netplay,remote_final)',
      'offsetof(MT_Netplay,stage_count)','offsetof(MT_Netplay,final_sent)',
      'sizeof(struct fieldStruct)','offsetof(struct fieldStruct,gameOver)','offsetof(MT_Netplay,remote_tick)','offsetof(MT_Netplay,stopped)']
(D/'layout.c').write_text('#include <stddef.h>\n#include "mt_network.c"\n#include "Megatris.c"\nconst unsigned short offsets[]={'+','.join(expr)+'};\n')
run('avr-gcc','-mmcu=atmega644','-Os','-DVIDEO_MODE=1','-DMEGATRIS_NET=1',
 '-DMODE1_FAST_VSYNC=1','-DMAP_COMPRESSION=1','-DMUSIC_ENGINE=STREAM','-DSTREAM_MUSIC_RAM=0',
 '-DSONG_SPEED=0','-DSOUND_MIXER=MIXER_TYPE_INLINE','-DSOUND_CHANNEL_5_ENABLE=0','-DF_CPU=28636360UL',
 '-fdata-sections','-I'+str(R),'-I'+str(U/'kernel'),'-I'+str(F/'client'),'-I'+str(F/'include'),
 '-c',D/'layout.c','-o',D/'layout.o')
run('avr-objcopy','-O','binary','-j','.rodata.offsets',D/'layout.o',D/'layout.bin')
net,play,phase,serial_phase,frame,state,role,checked,waiting,pending,field_size,over,remote_tick,stopped=struct.unpack('<14H',(D/'layout.bin').read_bytes())
net+=sym['mtStorage'];play+=sym['mtStorage']
clients=[];processes=[];logs=[];seen=[{},{}];matched=set();started=time.monotonic()
def read(a,addr,n=1): return int.from_bytes(a.memory('SRAM',addr,n),'little')
def press(a,mask):
 a.command(f'SET_INPUT 0 {mask} 5');a.frames(5);a.command('SET_INPUT 0 0 5');a.frames(5)
def controls(i,tick):
 if tick<180:return 0
 cycle=tick%24
 if cycle==0:return 16 # normal hard drop, producing a natural loss/result
 if i==1 and cycle<14:return 64 if (tick//96)%2 else 128
 return 0
try:
 for i,path in enumerate(args.config):
  # Import only ESP settings, never unrelated user's UI/debug configuration.
  settings={}
  for line in path.read_text().splitlines():
   m=re.match(r'([A-Za-z0-9_]+)=(.*)',line)
   if m and m[1].startswith(('Serial','Esp','Ssl','Wifi','Uart','Baud')):settings[m[1]]=m[2].strip().strip('"')
  assert settings.get('EspAtTranslinkHost')=='uzenet.us','Expected live uzenet.us configuration'
  assert settings.get('SslAuthMode0')=='3','Mutual TLS and server verification are required'
  for key,value in settings.items():
   if key.startswith(('SslPkiCertPath','SslPkiKeyPath','SslCaPath')) and value:
    assert Path(value).is_absolute() and Path(value).is_file(), 'Missing absolute credential path: '+key
  settings.update(Baud='115200',SerialRoute='1',EspEmulationModel='1',EspAtFirmwareProfile='2',
                  FrameRateLimiter='1',ResidentBootloader='0',AudioMasterVolume='0',RenderPath='3')
  folder=D/str(i);folder.mkdir();cfg=folder/'player.cfg'
  cfg.write_text(''.join(f'{k}="{v}"\n' for k,v in settings.items()))
  with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
  log=(folder/'emulator.log').open('w');logs.append(log)
  proc=subprocess.Popen([str(args.emulator),'--headless','--paused','--config',str(cfg),'--api-port',str(port),str(rom)],cwd=folder,
    env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log);processes.append(proc)
  for _ in range(100):
   try:
    a=Api(port);a.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);break
   except OSError:
    assert proc.poll() is None,'Emulator exited';time.sleep(.1)
  else:raise RuntimeError('Emulator startup timed out')
  clients.append(a);a.frames(90);press(a,32);press(a,32)
 # Both select UZENET together through normal controller inputs.
 for a in clients:
  a.command(f'BREAK SET {sym["MT_NetplayCaptureLocalInput"]//2}')
  a.command('SET_INPUT 0 8 5')
 snapshots=[None,None];finished=[False,False];last_ticks=[0,0];last_phases=None
 rounds=[];paused_progress=None
 for round_no in range(2):
  finished=[False,False];last_ticks=[0,0]
  for display in range(18000):
   for i,a in enumerate(clients):
    pc=a.command('READ_REGS')['pc']
    if pc==sym['MT_NetplayCaptureLocalInput']//2:
     last_ticks[i]=read(a,play+frame,2)
     a.command('BREAK CLEAR ALL');a.command('STEP_INTO');a.wait()
     a.command(f'BREAK SET {sym["MT_NetplayCaptureLocalInput"]//2}')
    if display>=5:a.command(f'SET_INPUT 0 {controls(i,last_ticks[i])} 2')
    a.command('RUN_FRAMES 1')
   for a in clients:a.wait()
   phases=[read(a,net+phase) for a in clients]
   if phases!=last_phases or display%200==0:
    print('round',round_no,'frames',display,'phases',phases,'ticks',last_ticks,flush=True);last_phases=phases
   assert 6 not in phases,'Network error: '+str(phases)
   # Pause the peer briefly: immediate owner input still advances independently.
   if paused_progress is None and min(last_ticks)>60 and read(clients[0],play+waiting)<=4:
    a=clients[0];a.command('BREAK CLEAR ALL');before=read(a,play+frame,2)
    a.command('SET_INPUT 0 64 12');a.frames(12)
    paused_progress=read(a,play+frame,2)-before
    assert paused_progress>=8,('Local input waited for peer',paused_progress)
    a.command(f'BREAK SET {sym["MT_NetplayCaptureLocalInput"]//2}')
   for i,a in enumerate(clients):
    finished[i]=bool(phases[i]==5 and read(a,play+checked) and read(a,play+pending) and not read(a,play+waiting) and not read(a,play+state))
   if all(finished):break
   if time.monotonic()-started>args.timeout:raise TimeoutError('Live test deadline exceeded')
  assert all(finished)
  for a in clients:a.command('BREAK CLEAR ALL');a.command('SET_INPUT 0 0 60')
  for a in clients:a.frames(60)
  snapshots=[a.memory('SRAM',sym['fields'],field_size*2) for a in clients]
  assert snapshots[0]==snapshots[1],'Final boards differ'
  rounds.append([read(a,play+frame,2) for a in clients])
  assert all(max(read(a,play+frame,2),read(a,play+remote_tick,2))>180 for a in clients)
  for i,a in enumerate(clients):a.screenshot(D/f'result-{round_no}-{i}.bmp')
  if round_no==0:
   # Navigation+confirm must only move the cursor, then release and move back.
   for a in clients:
    press(a,32|256);assert read(a,sym['networkMode'])==1
    press(a,16);press(a,256)
    a.command(f'BREAK SET {sym["MT_NetplayCaptureLocalInput"]//2}')
  else:
   for a in clients:
    press(a,32);press(a,256);a.frames(30)
    assert read(a,sym['networkMode'])==0,'QUIT failed'
 report=dict(passed=True,server='uzenet.us',round_owner_ticks=rounds,
   paused_peer_local_steps=paused_progress,continue_match=True,quit_menu=True,
   final_boards_match=True,server_verification=True,rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),hardware_tested=False)
 (D/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)

except Exception as e:
 (D/'failure.json').write_text(json.dumps(dict(passed=False,error=str(e)),indent=2)+'\n')
 print('Evidence:',D,flush=True);raise
finally:
 for a in clients:a.close()
 for p in processes:
  p.terminate()
  try:p.wait(timeout=5)
  except subprocess.TimeoutExpired:p.kill();p.wait()
 for log in logs:log.close()
