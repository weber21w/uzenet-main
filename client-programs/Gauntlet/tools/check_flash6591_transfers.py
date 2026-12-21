"""Byte-exact legacy UART snapshot and fixed-bank projectile transfers."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/flash6591-transfers';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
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
  off['LEVEL_MAP']=4128
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):
   api.command(f'SET_INPUT 0 {mask} 20');api.command('STEP_INTO');run('gauntlet_update_begin');run('gauntlet_frame_ready')
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('FireballsTick')
  sp=api.command('READ_REGS')['sp'];cache=sym['s240_cache']&4095
  def redirect(name,args=()):
   put('SRAM',sp+1,(sym[name]//2).to_bytes(2,'big'))
   for reg,value in args:api.command(f'WRITE_REG R{reg} {value}')
   api.command('STEP_INTO');run(name)
   api.command('WRITE_MEM IO 93 '+str(sp&255)+' '+str(sp>>8))
  redirect('PlayerOtherClass',((24,1),))
  def call(name,args=()):
   redirect(name);redirect('PlayerOtherClass',args)
  import hashlib
  fields=[('monster_paused', 1), ('monster_stress', 1), ('monster_active', 1), ('monster_peak', 1), ('monster_work_limit', 1), ('monster_cursor', 1), ('monster_tick', 2), ('previous', 2), ('player_enabled', 1), ('player_x', 1), ('player_y', 1), ('player_direction', 1), ('player_health', 2), ('player_px', 2), ('player_py', 2), ('player_treasure', 2), ('player_keys', 1), ('player_bombs', 1), ('player_transition', 1), ('player_rank', 1), ('player_notice', 1), ('player_exit', 1), ('player_class', 1), ('room_frames', 2), ('exit_next', 1), ('player_moves', 2), ('player_pose', 1), ('shots', 12), ('player_attack', 1), ('player_teleport', 1), ('player_invulnerable', 1), ('player_dirty', 1), ('player_firing', 1), ('door_group', 1), ('door_cursor', 1), ('bomb_cursor', 1), ('bomb_held', 1), ('bomb_class', 1), ('other', 33), ('dead_players', 1), ('player_count', 1), ('s240_x', 2), ('s240_y', 2), ('gauntlet_level_request', 1), ('health_clock', 1), ('game_frame', 2), ('password_key', 2), ('player_upgrades', 1), ('player_repellent', 1), ('player_repellent_time', 1)]
  binary=(OUT/'Gauntlet.bin').read_bytes()
  table=sym['state_fields']
  for i,(name,size) in enumerate(fields):
   pointer=sym[name]&65535
   assert 0x100<=pointer and pointer+size<=0x1100,(name,pointer,size)
   entry=int.from_bytes(binary[table+i*2:table+i*2+2],'little')
   length=(entry>>12)+1
   if length==16:length=33
   assert ((entry&4095)+0x100,length)==(pointer,size),(name,entry)
  # Exercise the first through last actor record, including NES timer mirrors.
  buffer=sym['shots']&4095
  for slot in range(128):
   payload=bytes([slot&63,slot%60,18 if slot&1 else 0,slot,7,1,(slot*13)&255,0])
   put('SRAM',buffer,payload)
   call('Put',((24,slot),(22,buffer&255),(23,buffer>>8)))
   assert api.memory('SPIRAM',off['LEVEL_ACTORS']+slot*8,8)==payload,('actor write',slot)
   put('SRAM',buffer,bytes(8))
   call('Get',((24,slot),(22,buffer&255),(23,buffer>>8)))
   assert api.memory('SRAM',buffer,8)==payload,('actor read',slot)
  total=sum(size for _,size in fields)
  for seed in (0,1,127,255):
   expected=bytes((seed+i*37)&255 for i in range(total));offset=0
   for name,size in fields:
    put('SRAM',sym[name],expected[offset:offset+size]);offset+=size
   put('SPIRAM',119999,b'\xa5'+bytes(total)+b'\x5a')
   call('MonstersSave')
   assert api.memory('SPIRAM',119999,total+2)==b'\xa5'+expected+b'\x5a',('save',seed)
   for name,size in fields:put('SRAM',sym[name],bytes(size))
   call('MonstersLoad')
   actual=b''.join(api.memory('SRAM',sym[name]&4095,size) for name,size in fields)
   assert actual==expected,('load',seed)
  # Use an existing scratch buffer; cover all six slots and adjacent canaries.
  buffer=sym['shots']&4095
  put('SPIRAM',120159,bytes([0xa5])*38)
  for slot in range(6):
   payload=bytes((slot*31+j*7)&255 for j in range(6))
   put('SRAM',buffer,payload)
   if 'FireballPut' in sym:
    call('FireballPut',((24,slot),(22,buffer&255),(23,buffer>>8)))
   else:
    # The compiler inlines the fixed-address wrapper. Exercise its actual
    # small-transfer ABI here; normal projectile updates are covered by TAS.
    address=(120160+slot*6)&65535
    call('SpiWriteSmall1',((24,address&255),(25,address>>8),(22,buffer&255),(23,buffer>>8),(20,6)))
   assert api.memory('SPIRAM',120160+slot*6,6)==payload
   put('SRAM',buffer,bytes(6))
   call('FireballGet',((24,slot),(22,buffer&255),(23,buffer>>8)))
   assert api.memory('SRAM',buffer,6)==payload
  assert api.memory('SPIRAM',120159,1)==b'\xa5' and api.memory('SPIRAM',120196,1)==b'\xa5'
  # New small-transfer adapters must clear a deliberately dirty count high
  # byte, preserve every payload byte, and leave adjacent bytes untouched.
  scratch=sym['s240_pair_lut']&4095;small_cases=0
  for bank in (0,1):
   address=64000;absolute=bank*65536+address
   for count in (1,2,31,128,255):
    payload=bytes((i*37+count+bank)&255 for i in range(count))
    for generic in (False,True):
     put('SRAM',scratch,payload);put('SPIRAM',absolute-1,b'\xa5'+bytes(count)+b'\x5a')
     if generic:
      regs=((24,bank),(22,address&255),(23,address>>8),(20,scratch&255),(21,scratch>>8),(18,count),(19,0xa5))
     else:
      regs=((24,address&255),(25,address>>8),(22,scratch&255),(23,scratch>>8),(20,count),(19,0xa5))
     suffix='' if generic else str(bank)
     call('SpiWriteSmall'+suffix,regs)
     assert api.memory('SPIRAM',absolute-1,count+2)==b'\xa5'+payload+b'\x5a',('small write',bank,count,generic)
     put('SRAM',scratch-1,b'\xa5'+bytes(count)+b'\x5a')
     call('SpiReadSmall'+suffix,regs)
     assert api.memory('SRAM',scratch-1,count+2)==b'\xa5'+payload+b'\x5a',('small read',bank,count,generic)
     small_cases+=1
   for value in (0,1,127,255):
    call('SpiWriteByte'+str(bank),((24,address&255),(25,address>>8),(22,value)))
    assert api.memory('SPIRAM',absolute,1)==bytes([value])
    call('SpiReadByte'+str(bank),((24,address&255),(25,address>>8)))
    assert api.command('READ_REGS')['regs'][24]==value,('byte read',bank,value)
  report=dict(passed=True,small_transfer_cases=small_cases,snapshot_fields=len(fields),snapshot_bytes=total,patterns=4,projectile_slots=6,actor_slots=128,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='UART55 state order, exact save/load, table pointer/length decode, snapshot canaries, all 128 actor transfer slots and all six projectile transfer slots.')
  (ROOT/'build/flash6591-transfers.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
