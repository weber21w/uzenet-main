"""Native treasure-results refill versus original $875f/$c81e."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/results2872-avr';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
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
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
  write('gauntlet_level',12);write('gauntlet_level_request',13);write('player_transition',1)
  put('SPIRAM',97088+0xc4,bytes([16]))
  api.command('SET_INPUT 0 8 120');api.command('STEP_INTO');run('PlayerResults')
  initial=api.command('READ_REGS');sp=initial['sp'];pc=sym['PlayerResults']//2
  io=api.memory('IO',0,256)
  assert int.from_bytes(io[93:95],'little')==sp,(sp,list(io[61:63]),list(io[93:95]))
  import sys,hashlib
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  rom=bytearray((ROOT/'build/results2872/writer-c82b.cpu').read_bytes())
  # Hero index: warrior, valkyrie, wizard, elf; four words per rank.
  cases=[]
  for hero in range(4):
   for rank in range(9):
    for escaped in range(4):
     for count in (1,2):
      write('player_count',count);write('player_class',hero);write('player_rank',rank)
      write('player_health',122,2);write('player_exit',escaped&1)
      raw=bytearray(range(33));raw[4:6]=(213).to_bytes(2,'little');raw[25]=rank;raw[27]=(escaped>>1)&1;raw[28]=(hero+1)%4
      put('SRAM',sym['other'],raw)
      # Independently execute the original final-award routine for each side.
      expected=[]
      for who in range(2):
       mem=list(rom);mem[0xa5]=count-1
       for j in range(2):
        h=hero if j==0 else (hero+1)%4
        mem[0x18b+j]=rank*8+h*2
        mem[0xa6+j]=0x40 if escaped&(1<<j) else 0
        value=122 if j==0 else 213;mem[0xb2+j]=value&255;mem[0xb4+j]=value>>8
       cpu=MPU(memory=mem);cpu.pc=0x875f;cpu.sp=253
       for _ in range(100):
        if cpu.pc==0x876f:break
        cpu.step()
       else:raise AssertionError('original result routine did not return')
       expected.append(mem[0xb2+who]+256*mem[0xb4+who])
      put('SRAM',sp+1,pc.to_bytes(2,'big'))
      api.command('WRITE_REG R24 0') # Final award, not a count-up frame.
      if (hero,rank,escaped,count)==(0,0,0,2):
       # Check a single swap, not just the round trip: every field must
       # arrive in the opposite context, including camera and combat state.
       fields=[('player_px',2),('player_py',2),('player_health',2),('player_treasure',2),('player_moves',2),('s240_x',2),('s240_y',2),('player_x',1),('player_y',1),('player_direction',1),('player_keys',1),('player_bombs',1),('player_pose',1),('player_attack',1),('player_invulnerable',1),('player_dirty',1),('bomb_held',1),('player_firing',1),('player_rank',1),('player_notice',1),('player_exit',1),('player_class',1),('player_upgrades',1),('player_teleport',1),('player_repellent',1),('player_repellent_time',1)]
       before=b''.join(api.memory('SRAM',sym[n],z) for n,z in fields)
       api.command('STEP_INTO');run('PlayerSwap')
       regs=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',regs['sp']+1,2),'big')
       api.command('STEP_INTO');api.command(f'RUN_TO {ret}');api.wait()
       assert api.memory('SRAM',sym['other'],33)==before
       assert b''.join(api.memory('SRAM',sym[n],z) for n,z in fields)==raw
       run('PlayerResults')
      else:
       api.command('STEP_INTO');run('PlayerResults')
      after=api.memory('SRAM',sym['other'],33)
      assert read('player_health',2)==expected[0],(hero,rank,escaped,count,expected)
      raw[4:6]=expected[1].to_bytes(2,'little')
      assert after==raw,(hero,rank,escaped,count,list(after),list(raw))
      assert (read('player_class'),read('player_rank'),read('player_exit'))==(hero,rank,escaped&1)
      api.command('WRITE_MEM IO 93 '+str(sp&255)+' '+str(sp>>8))
      assert api.command('READ_REGS')['sp']==sp
      cases.append(dict(hero=hero,rank=rank,escaped=escaped,players=count,health=expected))
  report=dict(passed=True,cases=cases,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='Native refill versus original $875f/$c81e for all characters/ranks, single/two players and escaped masks; inactive context bytes preserved.')
  (ROOT/'build/results2872-avr.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed',len(cases),'original/native health award cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
