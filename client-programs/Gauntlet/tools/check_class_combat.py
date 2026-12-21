"""AVR regression: NES class damage, armour and potion results for both players."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT,OUT

def main():
 d=ROOT/'build/class-combat-check';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','FRNT*.DAT','PAUSE.DAT','ROUTES.DAT'):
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
  data=json.loads((ROOT/'build/characters/export.json').read_text())
  reference=json.loads((ROOT/'build/characters/combat-reference.json').read_text())
  contact=json.loads((ROOT/'build/melee398-reference.json').read_text())
  assert contact['passed'] and all(c['kind']==0 for c in contact['base_hero_contact_cases'])
  def actor(slot=0):return struct.unpack('<6BH',api.memory('SPIRAM',off['LEVEL_ACTORS']+slot*8,8))
  def fixture(kind,hp):
   write('monster_paused',2)
   api.command('SET_INPUT 0 0 1000');api.command('SET_INPUT 1 0 1000');api.frames(3);run('gauntlet_frame_ready')
   write('monster_paused',0);write('monster_work_limit',0);write('player_count',1)
   write('player_px',112,2);write('player_py',80,2);write('player_x',14);write('player_y',10)
   write('player_health',1000,2);write('player_invulnerable',0);write('player_attack',0)
   write('player_attacks',0,2);write('player_kills',0,2);write('player_hits',0,2);write('monster_tick',20,2)
   write('player_bombs',9);write('bomb_held',0);write('bomb_cursor',128)
   put('SRAM',sym['shots'],bytes(12));put('SRAM',sym['active_bits'],bytes([1])+bytes(15))
   put('SPIRAM',off['LEVEL_OCCUPANCY'],bytes(3840))
   put('SPIRAM',off['LEVEL_OBJECT_KIND'],bytes([kind])+bytes(127))
   put('SPIRAM',off['LEVEL_ACTORS'],struct.pack('<6BH',16,10,kind,0,hp,1,0))
   for y in (10,11):put('SPIRAM',off['LEVEL_OCCUPANCY']+y*64+16,b'\1\1')
   other=(read('player_class')+1)%4
   put('SRAM',sym['other'],struct.pack('<7H15B',80,80,1000,0,0,0,0,10,10,0,0,9,0,0,0,0,0,0,0,0,0,other))
   write('monster_active',1);write('monster_cursor',0);write('s240_x',0,2);write('s240_y',0,2)
  run('gauntlet_frame_ready')
  report['cases']=0
  for hero in range(4):
   write('player_class',hero);put('SRAM',sym['other']+28,bytes([(hero+1)%4]))
   write('gauntlet_level_request',0);api.command('STEP_INTO');run('gauntlet_level_loaded');run('gauntlet_frame_ready')
   for name in ('LEVEL_BLOCKED','LEVEL_OCCUPANCY','LEVEL_INTERACTION'):put('SPIRAM',off[name],bytes(3840))
   put('SPIRAM',off['LEVEL_ACTORS'],bytes(1024))
   c=data[hero]['combat']
   # Primary melee and projectile strength; the secondary shot must use its owner.
   for action in ('melee','shot','other-shot'):
    fixture(0x13,3)
    if action=='melee':
     for _ in range(4):
      step(128)
      if read('player_attacks',2):break
     # Full player dispatch leaves the center probe's $73=$80 in place;
     # the isolated arithmetic oracle explicitly supplies $73=0 instead.
     damage=3;assert read('player_attacks',2)==1
    else:
     who=action=='other-shot';write('player_count',2 if who else 1)
     shot=struct.pack('<HHBB',124,86,2,64)
     put('SRAM',sym['shots'],bytes(6)+shot if who else shot+bytes(6))
     step();damage=data[(hero+1)%4]['combat']['shot'] if who else c['shot']
    hp=max(0,3-damage);assert actor()[2:5:2]==((0x13,hp) if hp else (0,3)),(hero,action,actor())
    report['cases']+=1
   for frame in (0,1):
    fixture(0x1e,3);write('monster_tick',frame,2)
    # Prime input before controlling the exact simulation tick parity.
    for _ in range(4):
     write('monster_tick',frame,2);step(128)
     if read('player_attacks',2):break
    assert read('player_attacks',2)==1
    hit_frame=read('monster_tick',2)&1
    original=next(r['result'] for r in reference['potion_and_generator_cases'] if r['action']=='melee' and r['hero']==hero and r['frame']==hit_frame)
    got=actor();assert (got[4] if got[2] else 0)==original[1],(hero,frame,got,original)
    if got[2]:assert got[2]==0x1c+got[4]-1
    report['cases']+=1
   for kind,name in ((0x12,'ghost'),(0x13,'grunt')):
    for hp in (1,2,3):
     fixture(kind,hp);write('monster_work_limit',2)
     for _ in range(4):
      step()
      if read('player_hits',2):break
     assert read('player_health',2)==1000-c[name][hp-1],(hero,name,hp,read('player_health',2))
     if kind==0x12:assert not actor()[2]
     report['cases']+=1
   for case in reference['potion_and_generator_cases']:
    if case['hero']!=hero or case['action']!='potion':continue
    fixture(case['kind'],case['hp']);write('player_px',64,2);write('player_x',8)
    # Keep actors stationary; budget remains available to process the blast.
    put('SPIRAM',off['LEVEL_ACTORS']+6,(30000).to_bytes(2,'little'));write('monster_work_limit',2)
    for _ in range(4):
     step(1)
     if read('bomb_cursor')<128:break
    assert read('player_bombs')==8 and read('bomb_class')==hero
    # A later context change cannot change an already-active blast's class.
    write('player_class',(hero+1)%4)
    for _ in range(45):
     step(1)
     if read('bomb_cursor')==128:break
    got=actor();actual=[got[2],got[4] if got[2] else 0]
    assert actual==case['result'],(case,actual)
    assert read('player_bombs')==8 and not read('s240_missed')
    write('player_class',hero);report['cases']+=1
   # Player 2 activates magic using its class, not the primary player's class.
   fixture(0x13,3);write('player_px',64,2);write('player_x',8);write('player_count',2)
   other=(hero+1)%4
   put('SRAM',sym['other'],struct.pack('<7H15B',80,80,1000,0,0,0,0,10,10,0,0,9,0,0,0,0,0,0,0,0,0,other))
   api.command('SET_INPUT 1 1 1000')
   for _ in range(4):
    step()
    if read('bomb_cursor')<128:break
   assert read('bomb_class')==other and api.memory('SRAM',(sym['other']+18)&4095,1)==bytes([8]),(hero,read('bomb_class'),read('bomb_cursor'),api.memory('SRAM',sym['other']&4095,29))
   api.command('SET_INPUT 1 0 1000');write('bomb_cursor',128)
   report['cases']+=1;print('Verified combat class',hero,flush=True)
  report['passed']=True
 except Exception as exc:report['error']=repr(exc);raise
 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2))
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
