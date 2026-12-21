"""AVR regression: contact combat, generator stages, sample decoder and errors."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT,OUT

def main():
 d=ROOT/'build/soak-moving-check';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','FRNT*.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text((OUT/'config.cfg').read_text()+f'\nApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(d/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={'passed':False}
 try:
  end=time.monotonic()+20
  while api is None:
   try:api=Api(port)
   except OSError:
    if time.monotonic()>end:raise
    time.sleep(.1)
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  off=json.loads((OUT/'level1.json').read_text())['regions']
  off['LEVEL_INTERACTION']=11840
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):
   api.command(f'SET_INPUT 0 {mask} 20');api.command('STEP_INTO');run('gauntlet_update_begin');run('gauntlet_frame_ready')
  guard_state=None;guard_samples=[]
  def check_guard():
   if guard_state:
    start,end=guard_state;data=api.memory('SRAM',start,end-start)
    untouched=next((n for n,b in enumerate(data) if b!=165),len(data));guard_samples.append(untouched)
    assert untouched>=64,('combat stack guard',untouched)
  def load():
   nonlocal guard_state
   check_guard()
   api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
   api.command('SET_INPUT 0 0 1000');write('monster_work_limit',0)
   start=sym['__bss_end']&65535;end=min(4352,api.command('READ_REGS')['sp']-64)
   put('SRAM',start,bytes([165])*(end-start));guard_state=(start,end)
  def actor(slot=0):return struct.unpack('<6BH',api.memory('SPIRAM',off['LEVEL_ACTORS']+slot*8,8))
  def fixture(kind,hp):
   load()
   for n in ('LEVEL_BLOCKED','LEVEL_OCCUPANCY','LEVEL_INTERACTION'):put('SPIRAM',off[n],bytes(3840))
   put('SPIRAM',off['LEVEL_ACTORS'],bytes(1024));put('SRAM',sym['active_bits']&4095,bytes([1])+bytes(15))
   put('SPIRAM',off['LEVEL_ACTORS'],struct.pack('<6BH',16,10,kind,0,hp,1,0))
   for y in (10,11):put('SPIRAM',off['LEVEL_OCCUPANCY']+y*64+16,b'\1\1')
   write('monster_active',1);write('monster_cursor',0);write('player_px',112,2);write('player_py',80,2);write('player_x',14);write('player_y',10)
   write('s240_x',0,2);write('s240_y',0,2);step()
  load()
  put('SRAM',sym['active_bits']&4095,bytes(16));write('monster_active',0)
  put('SPIRAM',off['LEVEL_ACTORS'],bytes(1024));put('SPIRAM',off['LEVEL_OCCUPANCY'],bytes(3840))
  write('player_health',9999,2);write('monster_work_limit',2)
  for name in ('LEVEL_BLOCKED','LEVEL_INTERACTION'):put('SPIRAM',off[name],bytes(3840))
  before=read('monster_tick',2);report['batches']=[]
  for n in range(150):
   api.command(f'SET_INPUT 0 {(128,32,64,16)[n%4]|256} 181');api.frames(180)
   after=read('monster_tick',2)
   row=dict(frames=(n+1)*180,updates=(after-before)&65535,music=read('music',2),music_wait=read('music_wait'),missed=read('s240_missed'),uart_recoveries=read('link_retries',2),pc=api.command('READ_REGS')['pc'])
   print(row,flush=True);report['batches'].append(row)
   assert row['updates']>=177,row
   assert not row['missed'],row
   before=after
  check_guard();report['stack_guard_untouched']=min(guard_samples);report['passed']=True
 except Exception as exc:
  report['error']=repr(exc)
  if api:report['cpu']=api.command('READ_REGS');report['runtime']={n:read(n,2 if n in ('music','monster_tick','game_music_frames') else 1) for n in ('music','monster_tick','game_music_frames','music_wait','s240_busy','s240_missed','link_state','link_tx_left')}
  raise
 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2))
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
