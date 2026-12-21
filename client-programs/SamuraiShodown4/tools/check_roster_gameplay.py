"""Live composition, identity, HUD and deadline checks across every selectable fighter and the three-rival ladder."""
import hashlib,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
from walk_reference import compose_stage,unpack,resident_pack
from hud_assets import fill
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/('roster-gameplay'+os.environ.get('SFA2_TEST_SUFFIX',''));D.mkdir(exist_ok=True);shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
only={tuple(map(int,x.split(':'))) for x in os.environ.get('SFA2_TEST_CASES','').split(',') if x}
m=json.loads((O/'assets.json').read_text());pack=(O/'WALK.DAT').read_bytes();sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;api=None;report=dict(passed=False);cases=[]
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api;api.combat_boot(sym)
 def run(label='walk_presented'):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def write(n,values,offset=0):api.command(f'WRITE_MEM SRAM {(sym[n]+offset)&4095} '+' '.join(map(str,values)))
 api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
 guard=sym['__bss_end'];api.command(f'WRITE_MEM SRAM {guard&4095} '+' '.join(['165']*128))
 for player in range(len(m['fighter_registry'])):
  for opponent in range(len(m['fighter_registry'])):
   identity=(opponent+1)%3 if opponent<3 else opponent
   if player!=0 and opponent!=0 and player!=identity:continue
   if only and (player,opponent) not in only:continue
   # Inject at reset entry, before FighterSelect refreshes the metadata.
   # Changing IDs inside GameSnapshot could interpret a legacy fighter's live
   # state using a new fighter's table format before the SD loader runs.
   api.command('SET_INPUT 0 0 3');api.command('STEP_INTO');api.frames(2)
   api.command('SET_INPUT 0 8 3');run('GameReset')
   write('game_player',[player]);write('game_opponent',[opponent])
   api.command('SET_INPUT 0 0 3');api.command('STEP_INTO');api.frames(10);run()
   while not read('walk_ready'):run()
   api.command('SET_INPUT 0 8 3');api.command('STEP_INTO');api.frames(10);api.command('SET_INPUT 0 0 3');api.frames(110)
   run('GameSnapshot');write('game',[144,144],135)
   assert read('game_player')==player and read('game_opponent')==opponent,('selected identities',player,opponent,read('game_player'),read('game_opponent'))
   identities=(player,(opponent+1)%3 if opponent<3 else opponent);seen=[set(),set()]
   pack=resident_pack((O/'WALK.DAT').read_bytes(),m,identities)
   music_offset,music_size=m['archive_music'][identity]
   archive=(O/'WALK.DAT').read_bytes()
   assert api.memory('SPIRAM',m['audio_music_slot'],music_size)==archive[music_offset:music_offset+music_size],('music bank',identities)
   for scene in range(90):
    if scene%15==0:api.command(f'SET_INPUT 0 {[128,132,6,516,1028,16][scene//15]} 12')
    run();state=list(api.memory('SRAM',sym['walk_shown'],6));actors=list(struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)))
    raw=api.memory('SRAM',sym['game'],137);data=bytearray(pack)
    panel=m['names_offset']+player*1280
    template=unpack(pack[panel:panel+1280],160).copy()
    panel=m['names_offset']+identity*1280
    template[:,80:]=unpack(pack[panel:panel+1280],160)[:,80:]
    hud=fill(template,api.memory('SRAM',sym['hud_hp'],2),api.memory('SRAM',sym['hud_super'],2),api.memory('SRAM',sym['hud_wins'],2),m['hud_colors'],read('hud_seconds'))
    actual_hud=api.memory('SPIRAM',m['hud_offset'],1280);expected_hud=bytes(((hud[:,::2]<<4)|hud[:,1::2]).ravel())
    assert actual_hud[:480]==expected_hud[:480],('HUD',identities,scene,read('hud_seconds'),[(n//80,n%80,a,b) for n,(a,b) in enumerate(zip(actual_hud,expected_hud)) if a!=b][:20],list(api.memory('SRAM',sym['hud_hp'],2)),[raw[5],raw[15]],list(api.memory('SRAM',sym['hud_super'],2)),list(raw[135:137]))
    if read('super_bg'):
     a=m['super_background_offset'];data[16+16*200:25616]=pack[a+16*200:a+25600]
    for slot,identity in enumerate(identities):
     address=actors[slot][0];seen[slot].add(address)
     allowed={r['offset'] for r in m['pose_library'] if r['fighter']==identity}
     if identity<2:allowed.update(r['offset'] for r in m['sprites'][identity*8:identity*8+8])
     if slot:allowed={a+m['alternate_graphics_delta'] for a in allowed}
     if api.memory('SRAM',sym['walk_vertical_flip']+slot,1)[0]:
      for r in m['pose_library']:
       base=r['offset']+(m['alternate_graphics_delta'] if slot else 0)
       if r['fighter']==identity and actors[slot][1]==r['width'] and actors[slot][2]<=r['height']:
        allowed.add(base+(r['height']-actors[slot][2])*(r['width']//2))
     assert address in allowed,('identity',identities,slot,scene,address,'frame_ids',api.memory('SRAM',sym['frame_ids'],4).hex(),'selected',api.memory('SRAM',sym['walk_cache']+200,36).hex(),'loading',read('walk_ready'))
    effects=list(struct.iter_unpack('<hBBBB',api.memory('SRAM',sym['walk_effects'],12)))
    flips=api.memory('SRAM',sym['walk_vertical_flip'],2)
    visual=[(*actor,flips[i]) for i,actor in enumerate(actors)]
    if read('walk_first_actor'):visual.reverse()
    for slot,(x,width,skip,face,top) in enumerate(effects):
     if not width:continue
     a=m['fighter_projectiles'][json.loads((R/'assets/fighters.json').read_text())[identities[slot]]['name']]+face*192
     sprite=unpack(pack[a:a+192],24)[:,skip:skip+width];a=len(data);data.extend(bytes(((sprite[:,::2]<<4)|sprite[:,1::2]).ravel()));visual.append((a,width,16,x-state[5],top))
    expected=compose_stage(data,state,visual)
    actual=api.memory('SPIRAM',read('walk_front',2)*65536,25600)
    # Scanout sources the first 16 rows from the separately checked HUD.
    # The hidden framebuffer rows are intentionally not repainted on stage load.
    if actual[m['hud_top']*200:]!=expected[m['hud_top']*200:]:
     report['pixel_failure']=dict(state=state,actors=actors,effects=effects,flips=list(flips),first_actor=read('walk_first_actor'),super_bg=read('super_bg'),differences=[(n//200,n%200,a,b) for n,(a,b) in enumerate(zip(actual,expected)) if n>=m['hud_top']*200 and a!=b][:30])
     (O/'roster-failure-actual.bin').write_bytes(actual);(O/'roster-failure-expected.bin').write_bytes(expected)
     raise AssertionError(('pixels',identities,scene,report['pixel_failure']))
    assert api.memory('SRAM',guard,32)==bytes([165])*32,('stack',identities,scene)
   cases.append(dict(player=player,opponent=identities[1],scenes=90,poses=list(map(len,seen)),music_bytes_verified=music_size))
   print(cases[-1],flush=True)
 for n in ('walk_missed','audio_music_underruns','audio_sfx_underruns'):assert read(n)==0,(n,read(n))
 q=api.memory('SRAM',sym['input_queue'],20);assert q[18]==0
 untouched=api.memory('SRAM',guard,128);safe=next((i for i,v in enumerate(untouched) if v!=165),128)
 report.update(passed=True,rom_sha256=hashlib.sha256((D/'SFA2.uze').read_bytes()).hexdigest(),cases=cases,stack_guard_bytes=safe,input_queue_peak=q[19],audio_underruns=0,missed_spi_deadlines=0)
except Exception as error:
 report.update(error=str(error),cases=cases)
 if api:
  try:report['failure_state']={n:read(n,2 if n=='walk_front' else 1) for n in ['walk_ready','walk_error','sync_phase','sync_pulse','walk_busy','walk_missed','walk_front']};report['failure_regs']=api.command('READ_REGS')
  except Exception:pass
 raise
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/('roster-probe-checks.json' if only else 'roster-gameplay-checks.json')).write_text(json.dumps(report,indent=2))
print(report)
