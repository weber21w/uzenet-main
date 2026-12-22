"""Two shipped AVR cartridges, real private Room/Identity and UART v4.

Reuses the configured native CUzeBox executable. Temporary identities/configs stay in the report
directory; no production account or network settings are changed.
"""
from pathlib import Path
import argparse,os,sys,subprocess,time,json,socket,shutil,hashlib,re
import emulator_host
ROOT=Path(__file__).resolve().parents[1]

def main():
 import check_emulator as em
 parser=argparse.ArgumentParser(description=__doc__)
 parser.add_argument('--source',type=Path,required=True)
 parser.add_argument('--emulator-tools',type=Path,required=True)
 parser.add_argument('--out',type=Path,required=True)
 parser.add_argument('--firmware',type=Path,default=ROOT/'default')
 parser.add_argument('--seconds',type=int,default=120)
 parser.add_argument('--updates',type=int,default=100)
 parser.add_argument('--checkpoint',type=Path,help='Load slot one from this UZE on the host')
 parser.add_argument('--audit-startup',action='store_true',help='Stop on unexpected pause flags or main-frame ABI changes')
 args=parser.parse_args()
 sys.path.insert(0,str(args.emulator_tools.resolve()))
 from uzenet_local import LocalNetwork
 live=args.firmware.resolve();work=args.out.resolve();work.mkdir(parents=True,exist_ok=True)
 network=LocalNetwork(args.source,work/'services',baud=9600)
 processes=[];apis=[];logs=[];report=dict(passed=False,public_server=False,hardware=False,rom_sha256=hashlib.sha256((live/'GAUNT128.UZE').read_bytes()).hexdigest(),emulator_sha256=hashlib.sha256(Path(emulator_host.executable()).read_bytes()).hexdigest())
 sym={p[2]:int(p[0],16)&65535 for line in (live/'Gauntlet.sym').read_text().splitlines() if len(p:=line.split())==3}
 sym['phase']=sym['s240_workspace']+1117
 sym['offset']=sym['s240_workspace']+1629
 checkpoint_record=None
 if args.checkpoint:
  from save_slots import transfer,find
  def record_crc(data):
   # BL5's exported BlockCrc uses reflected CRC-16/IBM.
   crc=65535
   for byte in data:
    crc^=byte
    for _ in range(8):crc=(crc>>1)^(0xa001 if crc&1 else 0)
   return crc
  saved=args.checkpoint.read_bytes();_,at,_=find(saved,'SAVES.DAT')
  records=[saved[at+n*512:at+(n+1)*512] for n in (0,1)]
  records=[r for r in records if r[:4]==b'GSV1' and r[4]==0 and record_crc(r[:510])==int.from_bytes(r[510:512],'little')]
  assert records,'Slot one must contain a valid checkpoint'
  checkpoint_record=records[0]
  if len(records)==2 and 0<(records[1][5]-records[0][5])%256<128:checkpoint_record=records[1]
  assert checkpoint_record[7]==2,'Checkpoint must contain two heroes'
  report['checkpoint']=dict(level=checkpoint_record[6],profile_seats=[])
 def party(memory):
  names=[('player_class',1),('player_rank',1),('player_health',2),('player_treasure',2),('player_keys',1),('player_bombs',1),('player_upgrades',1)]
  first=b''.join(memory[sym[n]:sym[n]+size] for n,size in names)
  other=memory[sym['other']:sym['other']+37]
  second=b''.join(other[a:a+size] for a,size in [(28,1),(25,1),(4,2),(6,2),(17,1),(18,1),(29,1)])
  return first+second+memory[sym['password_key']:sym['password_key']+2]
 def read(i,name,n=1):return int.from_bytes(apis[i].memory('SRAM',sym[name],n),'little')
 def put(i,name,value):apis[i].command(f'WRITE_MEM SRAM {sym[name]&4095} {value}')
 def run(i):
  # RUN_TO is a one-shot stop. A persistent execute breakpoint also stops
  # STEP_INTO on the same instruction and would freeze this fixture's host.
  apis[i].command('STEP_INTO');apis[i].wait()
  apis[i].command(f'RUN_TO {sym["gauntlet_frame_ready"]//2}')
 def launch(i):
  folder=work/'services'/f'player-{i+1}'
  for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(live/name,folder/name)
  if checkpoint_record and not i:
   rom=folder/'GAUNT128.UZE';rom.write_bytes(transfer(args.checkpoint.read_bytes(),rom.read_bytes()))
  cfg=folder/'config.cfg';text=cfg.read_text()
  with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
  cfg.write_text(text+f'\nApiServer=1\nApiServerPort={port}\nResidentBootloaderVersion=5\nSystemMessages=0\nFrameRateLimiter=1\nFrameMerge=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
  output=(folder/'emulator.log').open('w');logs.append(output)
  proc=subprocess.Popen([emulator_host.executable(),'--headless','--config',str(cfg),str(folder/'GAUNT128.UZE')],cwd=folder,env=dict(os.environ,CUZEBOX_UZENET_TRACE="1"),stdout=output,stderr=output);processes.append(proc)
  em.OUT=folder
  for _ in range(300):
   try:api=em.Api(port,skip_frontend=not(checkpoint_record and not i));break
   except OSError:
    assert proc.poll() is None,('emulator exit',proc.returncode)
    time.sleep(.1)
  else:raise TimeoutError('Emulator API')
  apis.append(api)
  if checkpoint_record and not i:
   # Use the real frontend and BL5 slot loader, then let the real transport run.
   import check_saves_emulator as saves
   saves.sym=sym;ui=object.__new__(saves.Session);ui.api=api
   ui.run('gauntlet_frontend_ready');ui.tap(8);ui.run('gauntlet_frontend_ready')
   for _ in range(2):ui.tap(32);ui.run('gauntlet_frontend_ready')
   assert read(i,'gauntlet_online')==1
   ui.tap(8);ui.run('gauntlet_frontend_ready');ui.tap(128);ui.run('gauntlet_frontend_ready')
   api.command('SET_INPUT 0 8 5');api.command('STEP_INTO');ui.run('gauntlet_save_menu_ready')
   ui.menu_tap(0);api.command('SET_INPUT 0 8 5');api.command('STEP_INTO');ui.run('gauntlet_checkpoint_waiting')
   assert read(i,'save_pending')==2 and party(api.memory('SRAM',0,4096))==checkpoint_record[8:28]
   regs=api.command('READ_REGS')['regs'];main_pointer=regs[28]|regs[29]<<8
   tick=read(i,'monster_tick',2);api.frames(120)
   assert read(i,'monster_tick',2)==tick and not read(i,'link_error')
   report['checkpoint'].update(waiting_world_frozen=True,initial_tick=tick)
  else:
   api.command(f'RUN_TO {sym["gauntlet_frame_ready"]//2}');api.wait()
   regs=api.command('READ_REGS')['regs'];main_pointer=regs[28]|regs[29]<<8
  assert not read(i,'s240_error')
  if args.audit_startup:
   report.setdefault('main_frame_pointers',[]).append(main_pointer)
  # UI selection is tested separately through controller input. Here skip its
  # long attract sequence to isolate real transport and late join behavior.
  api.command('SERIAL_TRACE ON');api.command('SERIAL_TRACE CLEAR')
  if checkpoint_record:
   api.command(f'BREAK SET {sym["LinkJoined"]//2}')
   if i:put(i,'player_class',(checkpoint_record[17]+1)&3)
  put(i,'gauntlet_online',1);api.command('RESUME')
 try:
  network.start()
  launch(0);started=time.monotonic();last_print=started;both=None;seen=[{},{}];matched=0;matched_keys=set();phases=[set(),set()];checking=False;join_started=None;join_vsync=None;join_fields=None
  ranges={'player_px':2,'player_py':2,'player_health':2,'player_treasure':2,'player_keys':1,'player_bombs':1,'player_class':1,'player_enabled':1,'monster_tick':2,'game_frame':2,'shots':12}
  while time.monotonic()-started<args.seconds:
   if join_started is None and any(read(i,"link_state")==2 for i in range(len(apis))):
    join_started=time.monotonic();join_vsync=read(0,"vsync_counter",2)
    report['snapshot_tick']=read(0,'monster_tick',2)
   if not checking and len(apis)==2 and all(read(i,'link_state')==3 for i in (0,1)):
    checking=True;both=time.monotonic();join_fields=(read(0,'vsync_counter',2)-join_vsync)&65535;print('Both players joined',flush=True)
    for i,api in enumerate(apis):
     api.command(f'SET_INPUT 0 {128 if i==0 else 32} 60000')
     api.command(f'RUN_TO {sym["gauntlet_frame_ready"]//2}')
     api.command('PROFILE CLEAR');api.command('PROFILE ON')
     if checkpoint_record:api.command(f'BREAK SET {sym["PauseScreen"]//2}')
   for i,api in enumerate(apis):
    state=api.command('GET_STATE')
    # Batch reads instead of paying a frame/API round trip for every field.
    memory=api.memory('SRAM',0,4096)
    def field(name,size=1):return int.from_bytes(memory[sym[name]:sym[name]+size],'little')
    phase=field('phase');phases[i].add(phase)
    if i==0 and phase in (9,10,11):report['compressed_bytes']=field('local_input',6)>>32
    error=field('link_error');assert not error,('link error',i,error,phase)
    if not state['paused']:continue
    cpu=api.command('READ_REGS') if checkpoint_record or args.audit_startup else None
    stopped_pc=(cpu['pc']&0x7fff) if cpu else None
    if args.audit_startup:
     hit=api.command('WATCH HIT')
     if hit['hit']:
      report['audit_failure']=dict(seat=i,watch=hit,regs=cpu,stack=api.command('CALLSTACK 24'))
      raise AssertionError(('unexpected pause flag',report['audit_failure']))
    if checkpoint_record and stopped_pc==sym['PauseScreen']//2:
     report.setdefault('pause_entries',[]).append(dict(seat=i,regs=cpu,monster_paused=field('monster_paused'),hud_valid=field('hud_valid')))
     api.command(f'BREAK CLEAR {sym["PauseScreen"]//2}')
     api.command('STEP_INTO');api.wait();api.command(f'RUN_TO {sym["gauntlet_frame_ready"]//2}');continue
    if checkpoint_record and stopped_pc==sym['LinkJoined']//2:
     assert field('save_pending')==2 and party(memory)==checkpoint_record[8:28],('checkpoint profile changed',i,party(memory).hex())
     report['checkpoint']['profile_seats'].append(i)
     if args.audit_startup:
      api.command(f'WATCH SET 0 SRAM W {sym["hud_valid"]}')
      api.command('WATCH VALUE 0 128')
     api.command(f'BREAK CLEAR {sym["LinkJoined"]//2}')
     api.command('STEP_INTO');api.wait();api.command('RESUME');continue
    if field('link_state')==3:
     if args.audit_startup:
      regs=cpu['regs'];pointer=regs[28]|regs[29]<<8
      assert pointer==report['main_frame_pointers'][i],('main frame pointer changed',i,hex(pointer),hex(report['main_frame_pointers'][i]))
     key=field('monster_tick',2)
     if args.audit_startup and key>=3:api.command('WATCH CLEAR 0')
     if key==report.get('snapshot_tick'):
      run(i);continue
     value=b''.join(memory[sym[n]:sym[n]+size] for n,size in ranges.items())
     # Other-player camera fields differ by view, but gameplay fields must agree.
     other=memory[sym['other']:sym['other']+37];value+=other[:10]+other[14:]
     seen[i][key]=value
     if key in seen[i^1] and key not in matched_keys:
      left=seen[i].pop(key);right=seen[i^1].pop(key)
      assert left==right,('world mismatch',key,left.hex(),right.hex())
      matched_keys.add(key);matched+=1
      if matched==1:report['first_gameplay_seconds']=round(time.monotonic()-both,2)
     if both is None and len(apis)==2 and read(i^1,'link_state')==3:both=time.monotonic();print('Both players joined',flush=True)
    run(i)
   if len(apis)==1 and read(0,'phase') in (6,7,8) and (checkpoint_record or read(0,'monster_tick',2)>300):
    print('Host advertising; launching late player',flush=True);report['host_updates_before_join']=read(0,'monster_tick',2);launch(1)
   if matched>=args.updates:
    if checkpoint_record:
     assert sorted(report['checkpoint']['profile_seats'])==[0,1]
     assert all(read(i,'save_pending')==0 for i in (0,1))
    report.update(passed=True,inputs=['right','down'],matched_updates=matched,elapsed_seconds=round(time.monotonic()-started,2),join_seconds=round(both-join_started,2),join_fields=join_fields,join_emulated_seconds=round(join_fields/60,2),phases=[sorted(s) for s in phases]);break
   if time.monotonic()-last_print>5:
    status=work/'services/room-status.json'
    if status.exists():shutil.copy2(status,work/f'room-status-{int(time.monotonic()-started)}.json')
    print('Network phases:',[read(i,'phase') for i in range(len(apis))],'states:',[read(i,'link_state') for i in range(len(apis))],'transfer bytes:',[read(i,'offset',2) for i in range(len(apis))],'ticks:',[read(i,'monster_tick',2) for i in range(len(apis))],'matched:',matched,flush=True);last_print=time.monotonic()
   time.sleep(.005 if checking else .1)
  else:raise TimeoutError('Two-player join/gameplay')
 finally:
  try:
   for i,api in enumerate(apis):
    api.command('PROFILE OFF')
    (work/f'cpu-{i}.json').write_text(json.dumps(dict(state=api.command('GET_STATE'),regs=api.command('READ_REGS'),stack=api.command('CALLSTACK 24'),profile=api.command('PROFILE_TOP 256')),indent=2)+'\n')
    (work/f'ram-{i}.bin').write_bytes(api.memory('SRAM',0,4096))
    if checkpoint_record:(work/f'spi-{i}.bin').write_bytes(api.memory('SPIRAM',0,131072))
    api.command('SERIAL_TRACE EXPORT RAW')
    api.command('SERIAL_TRACE EXPORT COOKED')
    (work/f'transport-{i}.json').write_text(json.dumps(dict(serial=api.command('SERIAL_STATUS'),esp=api.command('ESP_STATUS'),trace=api.command('SERIAL_TRACE READ 0 256'),state=api.memory('SRAM',sym['serial'],42).hex()),indent=2)+'\n')
   report['last_states']=[{'phase':read(i,'phase'),'state':read(i,'link_state'),'error':read(i,'link_error')} for i in range(len(apis))]
  except (OSError,RuntimeError,ValueError) as error:
   print("Diagnostic export failed:",error,flush=True)
  for api in apis:api.close()
  for proc in processes:
   if proc.poll() is None:proc.terminate()
   proc.wait()
  for output in logs:output.close()
  network.stop();(work/'report.json').write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps(report,indent=2))

if __name__=='__main__':main()
