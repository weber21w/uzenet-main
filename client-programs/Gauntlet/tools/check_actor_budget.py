"""AVR crowded-world scheduling: 48 fast actors, generators and demon fire."""
import json,socket,struct,subprocess,time,shutil,sys,hashlib
import check_emulator
from native_actor_fixture import rebuild_actor_index,insert_door
from check_emulator import Api,ROOT,OUT

def main():
 actor_count=int(sys.argv[sys.argv.index('--actors')+1]) if '--actors' in sys.argv else 48
 frames=int(sys.argv[sys.argv.index('--frames')+1]) if '--frames' in sys.argv else 180
 measure_only='--measure-only' in sys.argv
 assert 1<=actor_count<=48 and frames>0
 wrapped='--wrap' in sys.argv
 doors='--doors' in sys.argv
 firmware=ROOT/sys.argv[sys.argv.index('--firmware-dir')+1] if '--firmware-dir' in sys.argv else OUT
 check_emulator.OUT=firmware
 diagnostic='--two-wizard' in sys.argv
 trace=diagnostic or '--trace' in sys.argv
 d=ROOT/('build/'+('wrapped-' if wrapped else '')+('door-' if doors else '')+'actor-budget-check'+('-baseline' if firmware!=OUT else '')+('-diagnostic' if diagnostic else '')+('-actors'+str(actor_count) if actor_count!=48 else ''));d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','FRNT*.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 shutil.copy2(firmware/'GAUNT128.UZE',d/'GAUNT128.UZE')
 if (firmware/'GUI.DAT').is_file():shutil.copy2(firmware/'GUI.DAT',d/'GUI.DAT')
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(d/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={'passed':False,'binary_sha256':hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest()}
 try:
  end=time.monotonic()+20
  while api is None:
   try:api=Api(port)
   except OSError:
    if time.monotonic()>end:raise
    time.sleep(.1)
  classes=(3,3)
  sym={v[2]:int(v[0],16) for line in (firmware/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  off=json.loads((OUT/'level1.json').read_text())['regions']
  off['LEVEL_INTERACTION']=11840
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):
   api.command(f'SET_INPUT 0 {mask} 20');api.command('STEP_INTO');run('gauntlet_update_begin');begin=api.command('READ_REGS')['cycle'];run('gauntlet_monsters_end');middle=api.command('READ_REGS')['cycle'];run('PlayerSpritesDraw');draw=api.command('READ_REGS')['cycle']
   if '--profile-draw' in sys.argv:
    run('gauntlet_draw_shots');shots_begin=api.command('READ_REGS')['cycle']
    run('gauntlet_draw_hud');hud_begin=api.command('READ_REGS')['cycle']
   run('gauntlet_frame_ready')
   if '--profile-draw' in sys.argv:report.setdefault('draw_cycles',[]).append([shots_begin-draw,hud_begin-shots_begin,api.command('READ_REGS')['cycle']-hud_begin])
   report.setdefault('stage_cycles',[]).append([middle-begin,draw-middle,api.command('READ_REGS')['cycle']-draw])
   report.setdefault('update_cycles',[]).append(api.command('READ_REGS')['cycle']-begin)
  guard_state=None;guard_samples=[]
  def check_guard():
   if guard_state:
    start,end=guard_state;data=api.memory('SRAM',start,end-start)
    untouched=next((n for n,b in enumerate(data) if b!=165),len(data));guard_samples.append(untouched)
    assert untouched>0,('combat stack exhausted',untouched)
    if not measure_only:assert untouched>=64,('combat stack guard',untouched)
  def load():
   nonlocal guard_state
   check_guard()
   api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
   if classes!=(3,3):
    write('player_class',classes[0]);put('SRAM',sym['other']+28,bytes([classes[1]]))
    write('gauntlet_level_request',0);api.command('STEP_INTO');run('gauntlet_level_loaded');run('gauntlet_frame_ready')
   api.command('SET_INPUT 0 0 1000');write('monster_work_limit',0)
   assert read('player_health',2)==9999 and read('player_bombs')==9
   write('player_health',1000,2);write('player_bombs',0)
   start=sym['__bss_end']&65535;end=min(4352,api.command('READ_REGS')['sp']-64)
   put('SRAM',start,bytes([165])*(end-start));guard_state=(start,end)
  for players in (1,2):
   for hero in (2,3):
    if diagnostic and (players,hero)!=(2,2):continue
    classes=(hero,hero);load();write('player_count',players)
    for n in ('LEVEL_BLOCKED','LEVEL_OCCUPANCY','LEVEL_INTERACTION'):put('SPIRAM',off[n],bytes(3840))
    actors=bytearray(1024);kinds=bytearray(128);active=bytearray(16)
    for slot in range(2,2+actor_count):
     n=slot-2;x=8+2*(n%12);y=14+2*(n//12)
     if wrapped:x=(x+48)&63
     kind=0x1c if n in (0,11) else 0x1f if n==47 else 0x12+n%3
     struct.pack_into('<6BH',actors,slot*8,x,y,kind,0,3 if kind<0x1c else 1,0,0)
     kinds[slot]=kind;active[slot>>3]|=1<<(slot&7)
     for yy in (y,y+1):put('SPIRAM',off['LEVEL_OCCUPANCY']+yy*64+x,bytes([slot+1])*2)
    put('SPIRAM',off['LEVEL_ACTORS'],actors);put('SPIRAM',off['LEVEL_OBJECT_KIND'],kinds)
    if 'active_bits' in sym:put('SRAM',sym['active_bits']&4095,active)
    else:rebuild_actor_index(api,off)
    put('SPIRAM',off['LEVEL_NES_RAM']+0xc6,bytes([7])) # fast movement flags
    write('monster_active',actor_count);write('monster_cursor',127);write('monster_work_limit',2);write('room_frames',0,2)
    put('SRAM',sym['other']&4095,struct.pack('<7H15B',192,80,9999,0,0,80,0,24,10,0,0,9,0,0,0,0,0,0,0,0,0,hero))
    write('player_health',9999,2);write('player_px',144,2);write('player_py',80,2);write('player_x',18);write('player_y',10)
    if wrapped:
     put('SPIRAM',off['LEVEL_NES_RAM']+0xc4,b'\x20')
     write('player_px',48,2);write('player_x',6);write('s240_x',448,2)
     put('SRAM',sym['other']&4095,struct.pack('<7H15B',80,80,9999,0,0,480,0,10,10,0,0,9,0,0,0,0,0,0,0,0,0,hero))
    assert read('player_exit')==0 and api.memory('SRAM',sym['other']+27,1)==b'\0'
    first=len(report.get('update_cycles',[]));counts=[];missed=0;last_missed=read('s240_missed')
    for frame in range(frames):
     if doors and frame%4==0:
      # A visible door stamp competes with movement, camera refill and actors.
      # Use an unused object slot so the 48-actor fixture stays intact.
      x=((read('s240_x',2)+96)&496)//2;y=(read('s240_y',2)+64)//16*8
      if 'active_bits' in sym:
       slot=100
       put('SPIRAM',off['LEVEL_NES_RAM']+0x480+slot,bytes([x]))
       put('SPIRAM',off['LEVEL_NES_RAM']+0x500+slot,bytes([y]))
       put('SPIRAM',15680+slot,b'\x7f');put('SPIRAM',off['LEVEL_OBJECT_KIND']+slot,b'\x0e')
      else:slot=insert_door(api,off,x,y)
      write('door_group',0)
      put('SPIRAM',off['LEVEL_NES_RAM']+0x6b,bytes([slot,128]))
     pad=(128 if frame<40 else 32 if frame<80 else 64 if frame<120 else 16)|(256 if frame%20<8 else 0)
     if trace:
      before_actors=api.memory('SPIRAM',off['LEVEL_ACTORS'],1024)
      before_timers=api.memory('SPIRAM',off['LEVEL_NES_RAM']+0x600,128)
     if '--profile-pc' in sys.argv and frame==35:api.command('PROFILE CLEAR');api.command('PROFILE ON')
     api.command(f'SET_INPUT 1 {pad^192} 20');step(pad)
     if '--profile-pc' in sys.argv and frame==35:
      api.command('PROFILE OFF')
      report['pc_profile']=[api.command(f'READ_PROFILE {pc} 128') for pc in range(0,32768,128)]
     if trace:
      report.setdefault('trace',[]).append(dict(frame=frame,x=read('player_px',2),y=read('player_py',2),other=list(api.memory('SRAM',sym['other']&4095,29)),cursor=read('monster_cursor'),work=read('monster_work'),interaction=read('interaction_work'),shots=list(api.memory('SRAM',sym['shots']&4095,12)),health=read('player_health',2),pose=read('player_pose'),door=read('door_group'),tick=read('monster_tick',2)))
     if trace and read('s240_missed'):
      after_actors=api.memory('SPIRAM',off['LEVEL_ACTORS'],1024)
      report['failed_actor_changes']=[dict(slot=i,before=list(before_actors[i*8:i*8+8]),after=list(after_actors[i*8:i*8+8])) for i in range(128) if before_actors[i*8:i*8+8]!=after_actors[i*8:i*8+8]]
      after_timers=api.memory('SPIRAM',off['LEVEL_NES_RAM']+0x600,128)
      report['failed_timer_reloads']=[dict(slot=i,kind=after_actors[i*8+2],before=before_timers[i],after=after_timers[i]) for i in range(128) if after_timers[i]>before_timers[i]]
      report['failure']=dict(players=players,hero=hero,frame=frame,actions=read('monster_work'),missed=read('s240_missed'))
     check_guard();report['stack_guard_untouched']=min(guard_samples)
     now_missed=read('s240_missed');missed+=(now_missed-last_missed)&255;last_missed=now_missed
     if not measure_only:assert not now_missed,(players,hero,frame,read('monster_work'),report['update_cycles'][-1])
     counts.append(read('monster_work'))
    check_guard()
    report.setdefault('scenarios',[]).append(dict(players=players,hero=hero,frames=frames,actors=actor_count,missed_video_frames=missed,max_cycles=max(report['update_cycles'][first:]),max_actor_actions=max(counts)))
    print(report['scenarios'][-1],flush=True)
  if not measure_only:report.pop('update_cycles');report.pop('stage_cycles')
  report['stack_guard_untouched']=min(guard_samples);report['passed']=min(guard_samples)>=64 and not any(s['missed_video_frames'] for s in report['scenarios']);report['measure_only']=measure_only
 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2))
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
