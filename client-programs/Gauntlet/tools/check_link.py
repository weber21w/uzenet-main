"""Run two actual AVR consoles over CUzeBox's TCP UART cable."""
from pathlib import Path
import json,socket,subprocess,time,shutil,sys
from check_emulator import Api,ROOT,OUT

def port():
 with socket.socket() as s:s.bind(('127.0.0.1',0));return s.getsockname()[1]
def main():
 menu_client='--menu' in sys.argv
 allow_overruns='--allow-frame-overruns' in sys.argv
 regions=json.loads((OUT/'level1.json').read_text())['regions']
 wall_probe=regions['LEVEL_NES_RAM']+0x37c
 syms={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
 procs=[];apis=[];logs=[];guards={};report={'passed':False,'frame_overruns_allowed':allow_overruns};cable=port()
 def read(i,n,size=1):return int.from_bytes(apis[i].memory('SRAM',syms[n]&4095,size),'little')
 def write(i,n,v,size=1):apis[i].command(f'WRITE_MEM SRAM {syms[n]&4095} '+' '.join(map(str,v.to_bytes(size,'little'))))
 def guard(i):
  start=syms['__bss_end']&65535;end=apis[i].command('READ_REGS')['sp']-64
  for addr in range(start,end,64):apis[i].command(f'WRITE_MEM SRAM {addr&4095} '+' '.join(['165']*min(64,end-addr)))
  guards[i]=(start,end)
 def state(i):return {n:read(i,n,2 if n in ('link_frame','link_block','gauntlet_asset_crc','link_retries','monster_tick','player_px','player_py','s240_x','s240_y') else 1) for n in ('link_state','link_error','link_frame','link_block','gauntlet_asset_crc','link_retries','view_player','player_count','monster_tick','player_px','player_py','s240_x','s240_y','s240_missed','s240_error','player_keys')}
 try:
  for i in range(2):
   d=ROOT/f'build/link-{i}';d.mkdir(exist_ok=True)
   for pat in ('*.exe','*.dll','GAUNT128.UZE','LVL*.DAT','MUS*.DAT','DEMO.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','FRNT*.DAT','PAUSE.DAT','ROUTES.DAT'):
    for p in OUT.glob(pat):shutil.copy2(p,d/p.name)
   p=port();(d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={p}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=1\nSpiRamPagesMode=3\nAudioMasterVolume=0\nSerialRoute="5"\nTcpSerialMode="{1-i}"\nTcpSerialHost="127.0.0.1"\nTcpSerialPort="{cable}"\nTcpSerialAutoReconnect="1"\nUartLogging="1"\nUartLoggingFile="uart.log"\n')
   startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
   log=(d/'emulator.log').open('w');logs.append(log)
   procs.append(subprocess.Popen([str(d/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log))
   end=time.monotonic()+20
   while True:
    try:apis.append(Api(p,skip_frontend=not(menu_client and i==1)));break
    except OSError:
     if time.monotonic()>end:raise
     time.sleep(.1)
   apis[i].command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix())
   if i==0:
    apis[0].command(f'RUN_TO {syms["gauntlet_frame_ready"]//2}');apis[0].wait()
    guard(0)
    # Leave a real death sack in the host world before the second console joins.
    write(0,'player_health',0,2);write(0,'player_keys',4);write(0,'player_bombs',1);write(0,'player_treasure',23,2)
    for _ in range(2):
     apis[0].command('STEP_INTO');apis[0].command(f'RUN_TO {syms["gauntlet_frame_ready"]//2}');apis[0].wait()
    assert read(0,'dead_players')==1 and apis[0].memory('SPIRAM',15808,1)==bytes([0x4a])
    # Restore the player away from the sack so it remains available on join.
    write(0,'player_px',112,2);write(0,'player_x',14);write(0,'dead_players',0)
    write(0,'player_health',777,2);write(0,'player_keys',3);write(0,'player_bombs',2);write(0,'player_treasure',19,2)
    write(0,'bomb_class',2);write(0,'player_rank',2);write(0,'player_notice',240);write(0,'room_frames',1500,2)
    write(0,'player_repellent',1);write(0,'player_repellent_time',11)
    apis[0].command('WRITE_MEM SPIRAM 120240 18')
    # A dormant projectile record must survive a join with the paused state.
    apis[0].command('WRITE_MEM SPIRAM 120160 100 0 120 0 2 0')
    apis[0].command(f'WRITE_MEM SPIRAM {wall_probe} 254')
    apis[0].command(f'WRITE_MEM SRAM {(syms["s240_workspace"]+4*256+93)&4095} 244 1')
    apis[0].command(f'RUN_TO {syms["gauntlet_link_ready"]//2}');time.sleep(.2)
   else:
    label='gauntlet_frontend_ready' if menu_client else 'gauntlet_level_loaded'
    apis[1].command(f'RUN_TO {syms[label]//2}');apis[1].wait();guard(1)
    if menu_client:write(1,'player_class',0)
    apis[1].command(f'RUN_TO {syms["gauntlet_link_ready"]//2}')
  end=time.monotonic()+180;last=0
  while time.monotonic()<end:
   states=[state(i) for i in range(2)]
   if time.monotonic()-last>5:print(states,flush=True);last=time.monotonic()
   if any(s['link_error']==3 for s in states):raise AssertionError(('level validation',states))
   if all(s['link_state']==3 for s in states) and all(a.command('GET_STATE')['paused'] for a in apis):break
   time.sleep(.2)
  else:raise AssertionError(('join timeout',states))
  report['joined']=states
  report['join_stack_guards']=[]
  for i,(start,end) in guards.items():
   data=apis[i].memory('SRAM',start,end-start)
   report['join_stack_guards'].append(next((n for n,b in enumerate(data) if b!=165),len(data)))
  print('Join stack margins',report['join_stack_guards'],flush=True)
  report['joined_from_title']=menu_client
  if menu_client:assert read(1,'gauntlet_frontend')==0 and read(1,'gauntlet_ready')==1
  report['initial_ticks']=[read(i,'monster_tick',2) for i in range(2)]
  assert read(0,'monster_tick',2)==read(1,'monster_tick',2),report['initial_ticks']
  for n,z in [('player_health',2),('player_keys',1),('player_bombs',1),('player_treasure',2),('other',33),('player_class',1),('dead_players',1),('player_rank',1),('player_notice',1),('player_exit',1),('room_frames',2),('bomb_class',1),('health_clock',1),('game_frame',1),('player_repellent',1),('player_repellent_time',1)]:
   assert apis[0].memory('SRAM',syms[n]&4095,z)==apis[1].memory('SRAM',syms[n]&4095,z),n
  assert read(1,'player_keys')==3 and read(1,'player_bombs')==2 and read(1,'player_treasure',2)==19
  assert read(1,'player_repellent')==1 and read(1,'player_repellent_time')>0
  # Full mutable map, collision, actors and original art must agree.
  # Scores now use MUSxx.DAT and are selected independently when each console
  # loads a room. They are not part of the mutable gameplay snapshot.
  resident=(OUT/'LVL000.DAT').stat().st_size
  a=apis[0].memory('SPIRAM',0,resident);b=apis[1].memory('SPIRAM',0,resident)
  assert a==b,('world mismatch',next(i for i in range(len(a)) if a[i]!=b[i]))
  report['independent_music_tracks']=[read(i,'game_music_track') for i in range(2)]
  for i,track in enumerate(report['independent_music_tracks']):
   score=(OUT/f'MUS{track:02d}.DAT').read_bytes()
   assert apis[i].memory('SPIRAM',resident,len(score))==score,('score load',i,track)
  for y in range(480):
   row=16384+y*134
   assert a[row:row+6]==a[row+128:row+134],('panorama guard',y)
  report['rebuilt_guard_rows_verified']=480
  assert apis[1].memory('SPIRAM',15808,1)==bytes([0x4a])
  assert apis[1].memory('SPIRAM',120224,6)==bytes([18,10,4,1,23,0])
  assert read(1,'player_rank')==2 and read(1,'room_frames',2)>0
  assert read(1,'bomb_class')==2
  report['passive_health_clock_snapshot']=True
  report['generator_frame_phase_snapshot']=True
  report['potion_class_snapshot']=True
  report['rank_and_room_clock_snapshot']=True
  report['death_sack_snapshot']=True
  assert apis[1].memory('SPIRAM',120240,16)==apis[0].memory('SPIRAM',120240,16)
  assert apis[1].memory('SPIRAM',wall_probe,1)==bytes([254])
  report['route_history_and_wall_bitmap_snapshot']=True
  assert apis[1].memory('SPIRAM',120160,24)==apis[0].memory('SPIRAM',120160,24)
  report['fireball_snapshot']=True
  assert apis[0].memory('SPIRAM',120256,7001)==apis[1].memory('SPIRAM',120256,7001)
  if menu_client:assert apis[0].memory('SRAM',(syms['other']+28)&4095,1)==bytes([0])
  report['mixed_characters_snapshot']=menu_client
  report['snapshot_bytes_verified']=len(a)+7001
  print('Snapshot and inventory matched',flush=True)
  def together(count):
   for tick in range(count):
    # Advance off an existing breakpoint before installing it again. Pause
    # only after game work, so UART's final transmitted byte has clocked out.
    for api in apis:api.command('STEP_INTO')
    labels=('gauntlet_update_begin','gauntlet_monsters_begin','gauntlet_monsters_end','PlayerSpritesDraw','gauntlet_frame_ready') if '--profile' in sys.argv else ('gauntlet_frame_ready',)
    times=[]
    for label in labels:
     for api in apis:api.command(f'RUN_TO {syms[label]//2}')
     for api in apis:api.wait()
     if '--profile' in sys.argv:times.append([api.command('READ_REGS')['cycle'] for api in apis])
    if times:
     measured=[[times[j+1][i]-times[j][i] for j in range(len(times)-1)] for i in range(2)]
     report.setdefault('profile_cycles',[]).append(measured);print('Frame stages',tick,measured,flush=True)
    assert read(0,'link_state')==3 and read(1,'link_state')==3,(tick,[state(i) for i in range(2)])
    assert read(0,'monster_tick',2)==read(1,'monster_tick',2),(tick,[state(i) for i in range(2)])
    assert read(0,'health_clock')==read(1,'health_clock'),(tick,'health clock')
    assert read(0,'link_frame',2)==read(1,'link_frame',2),(tick,'input sequence')
    if not allow_overruns:assert not read(0,'s240_missed') and not read(1,'s240_missed'),(tick,'video deadline',[state(i) for i in range(2)])
  initial_tick=read(0,'monster_tick',2)
  apis[0].command('SET_INPUT 0 64 1000');apis[1].command('SET_INPUT 0 128 1000')
  together(20)
  assert read(0,'monster_tick',2)==(initial_tick+20)&65535
  assert apis[0].memory('SRAM',syms['s240_address']&4095,3)!=apis[1].memory('SRAM',syms['s240_address']&4095,3),'cameras did not separate'
  report['independent_cameras']=True
  print('Independent cameras and movement passed',flush=True)
  for api in apis:api.command('SET_INPUT 0 0 1000')
  # Corrupt one incoming input packet and discard a queued packet, exercising
  # CRC rejection and replay of the previous input without double simulation.
  seq=read(0,'link_frame',2);before=read(0,'link_retries',2)
  bad=bytes([167,71,seq&255,seq>>8,128,0,0,0,0,0])
  apis[0].command(f'WRITE_MEM SRAM {syms["link_rx"]&4095} '+' '.join(map(str,bad)))
  write(0,'rx_tail',0);write(0,'link_rx_head',10);write(0,'used',0)
  together(10);assert read(0,'link_retries',2)>before
  report['corrupt_packet_recovered']=True
  print('Corrupted input recovered',flush=True)
  assert apis[0].memory('SPIRAM',96064,1024)==apis[1].memory('SPIRAM',96064,1024)
  report['lockstep_updates']=30
  # Both screens show the map, and either console can continue the same game.
  for i,api in enumerate(apis):
   write(i,'room_frames',0,2);write(i,'player_transition',1);write(i,'gauntlet_level_request',1)
   api.command('SET_INPUT 0 0 1000');api.command('STEP_INTO')
  for api in apis:api.command(f'RUN_TO {syms["gauntlet_route_ready"]//2}')
  for api in apis:api.wait()
  assert all(read(i,'link_state')==3 and not read(i,'s240_error') for i in range(2))
  assert apis[0].memory('SPIRAM',120240,16)==apis[1].memory('SPIRAM',120240,16)
  for api in apis:api.command('RUN_FRAMES 30')
  for api in apis:api.wait()
  apis[1].command('SET_INPUT 0 256 60')
  for api in apis:api.command(f'RUN_TO {syms["gauntlet_level_loaded"]//2}')
  for api in apis:api.wait()
  for api in apis:api.command(f'RUN_TO {syms["gauntlet_frame_ready"]//2}')
  for api in apis:api.wait()
  assert all(read(i,'gauntlet_level')==1 and read(i,'link_state')==3 for i in range(2)),[(read(i,'gauntlet_level'),state(i)) for i in range(2)]
  for api in apis:api.command('SET_INPUT 0 0 1000')
  together(5);report['linked_route_transition']=True
  assert read(0,'game_frame')==read(1,'game_frame')
  report['linked_route_phase_matched']=True
  # Exercise the results countdown and its release wait on both peers.
  # Mark this room as a treasure fixture; leave both real loaders intact.
  result_flag=json.loads((OUT/'level1.json').read_text())['regions']['LEVEL_NES_RAM']+0xc4
  for i,api in enumerate(apis):
   flag=api.memory('SPIRAM',result_flag,1)[0]
   api.command(f'WRITE_MEM SPIRAM {result_flag} {flag|16}')
   write(i,'player_transition',1);write(i,'gauntlet_level_request',2)
   api.command('SET_INPUT 0 0 1000');api.command('STEP_INTO')
   api.command(f'RUN_TO {syms["RouteTick"]//2}')
  for api in apis:api.wait()
  assert all(read(i,'game_frame')==8 and read(i,'room_frames',2)==1800 for i in range(2))
  apis[1].command('SET_INPUT 0 8 90')
  for api in apis:api.command(f'RUN_TO {syms["gauntlet_route_ready"]//2}')
  for api in apis:api.wait()
  assert read(0,'game_frame')==read(1,'game_frame')
  assert read(0,'room_frames',2)==read(1,'room_frames',2)
  apis[1].command('SET_INPUT 0 256 30')
  for api in apis:api.command(f'RUN_TO {syms["gauntlet_level_loaded"]//2}')
  for api in apis:api.wait()
  for api in apis:api.command(f'RUN_TO {syms["gauntlet_frame_ready"]//2}')
  for api in apis:api.wait()
  assert all(read(i,'gauntlet_level')==2 and read(i,'link_state')==3 for i in range(2))
  assert read(0,'game_frame')==read(1,'game_frame')
  for api in apis:api.command('SET_INPUT 0 0 1000')
  together(5);report['linked_results_and_route_phase_matched']=True
  if not allow_overruns:assert not read(0,'s240_missed') and not read(1,'s240_missed')
  # A stopped peer causes a bounded wait, then local play. Reconnecting
  # automatically transfers the host's newer inventory and world again.
  apis[1].command('SERIAL_SET ROUTE 0')
  apis[0].frames(180)
  apis[0].command('STEP_INTO');apis[0].command(f'RUN_TO {syms["gauntlet_frame_ready"]//2}');apis[0].wait()
  assert read(0,'link_state')==0 and read(0,'link_error')==2,state(0)
  write(0,'player_keys',5)
  print('Disconnected peer timed out; reconnecting',flush=True)
  apis[1].command('SERIAL_SET ROUTE 5')
  for api in apis:api.command(f'RUN_TO {syms["gauntlet_link_ready"]//2}')
  end=time.monotonic()+180
  while time.monotonic()<end:
   if all(api.command('GET_STATE')['paused'] for api in apis):break
   time.sleep(.2)
  else:raise AssertionError('reconnect timeout')
  assert read(0,'link_state')==3 and read(1,'link_state')==3
  assert read(0,'player_keys')==5 and read(1,'player_keys')==5,('rejoin inventory',[state(i) for i in range(2)])
  assert read(0,'monster_tick',2)==read(1,'monster_tick',2)
  assert apis[0].memory('SPIRAM',0,resident)==apis[1].memory('SPIRAM',0,resident)
  together(5);report['disconnect_rejoin']=True
  before=[read(i,'link_frame',2) for i in range(2)]
  for api in apis:api.command('RUN_FRAMES 120')
  for api in apis:api.wait()
  report['continuous_updates_per_120_video_frames']=[(read(i,'link_frame',2)-before[i])&65535 for i in range(2)]
  assert all(read(i,'link_state')==3 and (allow_overruns or not read(i,'s240_missed')) for i in range(2))
  if not allow_overruns:assert min(report['continuous_updates_per_120_video_frames'])>=30,report
  report['states']=[state(i) for i in range(2)]
  report['stack_guards']=[]
  for i,(start,end) in guards.items():
   data=apis[i].memory('SRAM',start,end-start);untouched=next((n for n,b in enumerate(data) if b!=165),len(data))
   report['stack_guards'].append(untouched);assert untouched>=64,(i,'link stack guard',untouched)
  report['serial_status']=[api.command('SERIAL_STATUS') for api in apis]
  report['passed']=True
 except Exception as exc:report['error']=repr(exc);raise
 finally:
  for a in apis:
   try:a.close()
   except OSError:pass
  for p in procs:
   if p.poll() is None:p.terminate()
   p.wait()
  for log in logs:log.close()
  (ROOT/'build/link-checks.json').write_text(json.dumps(report,indent=2))
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
