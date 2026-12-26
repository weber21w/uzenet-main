"""Own a local Room and two real AVR emulator instances; no public accounts."""
from pathlib import Path
import argparse,hashlib,json,os,socket,subprocess,sys,time,zlib
R=Path(__file__).resolve().parents[1]
E=Path('/home/datastream/dev/cuzebox-ex')
U=R.parents[1] if (R.parents[1]/'uzenet-room/uzenet-room-server.c').exists() else Path('/home/datastream/dev/uzenet-main')
sys.path.insert(0,str(E/'tools'))
from cuzebox_api import CUzeBoxApi

def port():
 with socket.socket()as s:s.bind(('127.0.0.1',0));return s.getsockname()[1]
def run(args):
 p=subprocess.run(list(map(str,args)),stdout=subprocess.PIPE,stderr=subprocess.PIPE)
 if p.returncode:raise RuntimeError(p.stderr.decode(errors='replace'))
def cert(work,name):
 c,k=work/(name+'.crt'),work/(name+'.key')
 run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-keyout',k,'-out',c,'-days','1','-subj','/CN='+name]);return c,k
def main():
 p=argparse.ArgumentParser();p.add_argument('--midi',action='store_true');p.add_argument('--coproc',action='store_true');p.add_argument('--profile',action='store_true',help='enable host instruction profiling for diagnosis');p.add_argument('--warmup',type=float,default=0);p.add_argument('--bootloader',type=Path,default=R/'default/Bootloader.hex');p.add_argument('--stack-guard',action='store_true');p.add_argument('--pipeline',action='store_true');p.add_argument('--results',action='store_true');p.add_argument('--sweep',action='store_true');p.add_argument('--duration',type=float,default=10);p.add_argument('--first-map',type=int,default=0);p.add_argument('--no-bots',action='store_true');p.add_argument('--realtime',action='store_true');p.add_argument('--emulator',type=Path,default=R/'build/network-emulator/cuzebox');p.add_argument('--rom',type=Path,default=R/'build/network-flow-candidate/MGABMB4X.UZE');p.add_argument('--elf',type=Path,default=R/'.network-flow-ex/MegaBomber.elf');a=p.parse_args()
 slot=0x1500 if a.coproc else (0x1400 if a.midi else 0x2000)
 paced=os.environ.get('MB_TEST_PACED')=='1'
 image_root=Path(os.environ.get('MB_TEST_IMAGE_ROOT',str(R)))
 music_theme=os.environ.get('MB_TEST_MUSIC_THEME')
 assert music_theme in(None,'standard','alternate')
 assert music_theme is None or a.midi
 rom_name='MGABMBCP.UZE' if a.coproc else ('MGABMBER.UZE' if a.midi else 'MGABMB4X.UZE')
 rom_sha256=hashlib.sha256(a.rom.read_bytes()).hexdigest()
 workprefix='.resident-network-pipeline-map' if a.pipeline else '.resident-network-map'
 if a.midi:workprefix='.resident-midi-network-pipeline-map'
 if a.coproc:workprefix='.resident-coproc-network-pipeline-map'
 out=R/f'build/network-pair-{time.time_ns()}';out.mkdir()
 import re
 nm=subprocess.check_output(['/home/datastream/toolchains/avr-gcc-7.3/bin/avr-nm','-n',str(a.elf)],text=True)
 sy={n:int(v,16)&4095 for v,t,n in re.findall(r'^([0-9a-f]+)\s+(\w)\s+(\S+)$',nm,re.M)}
 resident_rounds=a.midi and 'MbReadSpriteTile' in sy
 active_image=29 if a.midi else 0
 c,k=cert(out,'localhost');rp=port()
 run(['cc','-std=gnu11','-O2','-pthread',f'-DPORT={rp}',f'-DUDP_PORT={rp}','-DUZENET_TEST_IDENTITY_UID=1','-DUZENET_TEST_IDENTITY_PERMISSIONS=96',f'-DCERT_FILE="{c}"',f'-DKEY_FILE="{k}"',f'-DROOM_SVC_SOCK_PATH="{out / "room.sock"}"',f'-DROOM_STATUS_PATH="{out / "room-status.json"}"',U/'uzenet-room/uzenet-room-server.c',U/'uzenet-identity/uzenet-identity-client.c',U/'uzenet-audit/native.c','-lssl','-lcrypto','-o',out/'room'])
 children=[];apis=[];logs=[]
 def spawn(args,cwd,log,env=None):
  f=log.open('w');logs.append(f);ch=subprocess.Popen(list(map(str,args)),cwd=cwd,env=env,stdout=f,stderr=subprocess.STDOUT);children.append(ch);return ch
 def read(i,n,count=1):return apis[i].command(f'READ_MEM SRAM {sy[n]} {count}')['values']
 def state(i):return {n:(read(i,n)[0]if n in sy else None)for n in ['uzenet_active','uzenet_network_mask','uzenet_local_mask','mb_net_error','mb_net_frame','guistate','gamestate','gameoptions']}
 def load_symbols(m):
  nonlocal sy,active_image
  active_image=m
  listing=subprocess.check_output(['/home/datastream/toolchains/avr-gcc-7.3/bin/avr-nm','-n',str(image_root/f'{workprefix}{m}/resident.elf')],text=True)
  sy={n:int(v,16)&4095 for v,t,n in re.findall(r'^([0-9a-f]+)\s+(\w)\s+(\S+)$',listing,re.M)}
 if resident_rounds:load_symbols(29) # The lobby runs in the frontend, before the selected arena.
 def enter_overlay(m):
  expected=zlib.crc32((image_root/f'{workprefix}{m}/resident.bin').read_bytes().ljust(61440,b'\xff'))
  wait(lambda:all(apis[i].command(f'READ_MEM FLASH {slot+22} 1')['values']==[m] and apis[i].command('GET_ROM_INFO')['live_flash_crc32']==expected for i in range(2)))
  load_symbols(m)
 def verify_image(m):
  expected=(image_root/f'{workprefix}{m}/resident.bin').read_bytes().ljust(61440,b'\xff')
  assert all(api.command('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(expected)for api in apis),('flashed image differs',m)
  if resident_rounds and m!=29:
   bank=(image_root/f'{workprefix}{m}/sprites.bin').read_bytes()
   for api in apis:
    actual=bytes(sum((api.command(f'READ_MEM SPIRAM {0x1d100+at} {min(128,len(bank)-at)}')['values']for at in range(0,len(bank),128)),[]))
    assert actual==bank,('live sprite cache differs',m)
 def setup_ready():
  if a.midi and not resident_rounds:enter_overlay(29)
  wait(lambda:all(read(i,'guistate')[0]==8 for i in range(2)))
  if a.midi:verify_image(active_image if resident_rounds else 29)

 def wait(pred,seconds=120):
  deadline=time.monotonic()+seconds
  while time.monotonic()<deadline:
   if pred():return
   assert all(c.poll()is None for c in children),'child exited'
   time.sleep(.1)
  raise AssertionError(('timeout',[state(i)for i in range(len(apis))]))
 def key(i,mask):
  apis[i].command(f'SET_INPUT 0 {mask} 100000');time.sleep(.5);apis[i].command('CLEAR_INPUT 0');time.sleep(.8)
 def sync_boundary():
  frames=[read(i,'mb_net_frame')[0]for i in range(2)]
  lead=frames[0]
  if ((frames[1]-lead)&255)<128:lead=frames[1]
  target=(lead+64)&255
  for api in apis:
   api.command('WATCH CLEAR ALL');api.command('WATCH HIT CLEAR')
   api.command(f'WATCH VALUE 0 {target}')
   api.command(f'WATCH SET 0 SRAM W {sy["mb_net_frame"]}')
  wait(lambda:all(apis[i].command('GET_STATE')['paused']for i in range(2)))
  assert all(read(i,'mb_net_frame')[0]==target for i in range(2))
  for api in apis:api.command('WATCH CLEAR ALL');api.command('WATCH HIT CLEAR')
  for name,size in [('prng',2),('roundtime',2),('score',1),('mb_pl',44),('mb_bm',112),('padstate',8),('oldpadstate',8),('uzenet_frame_pad',4)]:
   # A combined --results --sweep run starts its sweep in the shared MIDI
   # frontend after the final victory. That overlay deliberately omits arena
   # timers and bomb state; its present fields must still match at the boundary.
   if name not in sy:
    assert a.midi and 'gamestate' not in sy, ('missing arena symbol',name)
    continue
   assert read(0,name,size)==read(1,name,size),('fixture boundary mismatch',name,target)
 try:
  spawn(['stdbuf','-oL','-eL',out/'room'],out,out/'room.log',dict(os.environ,UZENET_UN_RELAY_IPV4='127.0.0.1'))
  time.sleep(.5)
  for i in range(2):
   w=out/str(i);w.mkdir();dc,dk=cert(out,'device'+str(i));cfg=dict(SerialRoute=1,EspEmulationModel=1,EspAtFirmwareProfile=2,Baud=9600,UartProfile=1,WifiMode=1,WifiName='UzenetTest',WifiPass='test',EspAtTranslinkEnabled=1,EspAtTranslinkKind=3,EspAtTranslinkHost='localhost',EspAtTranslinkPort=rp,SslAuthMode0=3,SslPkiNum0=0,SslCaNum0=0,SslCaPath0=c,SslPkiCertPath0=dc,SslPkiKeyPath0=dk,ResidentBootloader=1,ResidentBootloaderFile=a.bootloader.resolve(),FastFlash=1,FrameRateLimiter=int(a.realtime))
   cfgpath=w/'guest.cfg';cfgpath.write_text(''.join((f'{n}={v}\n' if n in ('ResidentBootloader','ResidentBootloaderFile','FastFlash','FrameRateLimiter') else f'{n}="{v}"\n')for n,v in cfg.items()))
   import shutil
   shutil.copy2(a.rom,w/rom_name);ap=port()
   spawn([a.emulator,'--headless',*([] if a.realtime else ['--unthrottled']),*(['--mic-p2','--mic-source','sine'] if a.coproc else []),'--api-port',ap,'--config',cfgpath,w/rom_name],w,w/'emulator.log',dict(os.environ,MB_TEST_NET_TRACE='1',**({'MB_TEST_TRACE_SRAM':str(sy['mb_net_stage'])} if 'mb_net_stage' in sy else {})))
   (w/'api-port.txt').write_text(str(ap))
   api=CUzeBoxApi(port=ap);apis.append(api);api.wait_ready(20)
   contract=bytes(int(v,16)for v in re.findall(r'0x([0-9a-f]+)',(R/'resident/boot_contract.inc').read_text()))
   browser_contract=bytes(int(v,16)for v in re.findall(r'0x([0-9a-f]+)',(R/'resident/browser_boot_contract.inc').read_text()))
   assert (bytes(api.command('READ_MEM FLASH 65420 88')['values'])==contract or bytes(api.command('READ_MEM FLASH 65450 84')['values'])==browser_contract),'known boot helper was not loaded'
  print('Owned pair:',out,flush=True)
  time.sleep(12 if a.coproc else 35)
  for i in range(2):
   print('Boot',i,apis[i].command('READ_REGS')['pc'],apis[i].command('ESP_STATUS'),flush=True)
   key(i,32);key(i,8)
  wait(lambda:all(read(i,'uzenet_network_mask')[0]==3 for i in range(2)))
  print('LOBBY',[state(i)for i in range(2)],flush=True)
  key(0,8);key(1,8)
  wait(lambda:all(read(i,'uzenet_active')[0] and read(i,'guistate')[0]==8 for i in range(2)))
  print('SETUP',[state(i)for i in range(2)],flush=True)
  host=0 if read(0,'uzenet_local_mask')[0]&1 else 1
  key(host,8)
  wait(lambda:all(read(i,'guistate')[0]==9 for i in range(2)))
  for _ in range(a.first_map):key(host,128)
  if music_theme:
   # Match confirmation toggles the theme bit on both clients.
   for api in apis:api.command(f'WRITE_MEM SRAM {sy["midi_battle_state"]} {4 if music_theme=="standard"else 0}')
  if a.first_map or a.midi:
   for api in apis:
    for pc in (0,0xf030//2,(slot+4)//2):api.command(f'BREAK SET {pc}')
  key(host,8)
  if a.first_map or a.midi:
   enter_overlay(a.first_map)
  wait(lambda:all(read(i,'guistate')[0]==0 and read(i,'gamestate')[0]&2 for i in range(2)))
  if a.first_map or a.midi:
   expected=(image_root/f'{workprefix}{a.first_map}/resident.bin').read_bytes().ljust(61440,b'\xff')
   for api in apis:
    assert api.command('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(expected),'flashed map CRC differs from linked image'
   (out/'handoff-verification.json').write_text(json.dumps({'passed':True,'map':a.first_map,'both_full_flash_CRCs_match':True,'reset_and_full_flash_breakpoints_armed':True}))
  print('PLAYING',[state(i)for i in range(2)],flush=True)
  if music_theme:
   expected=0 if music_theme=='standard'else 4
   assert all(read(i,'midi_battle_state')[0]&4==expected for i in range(2))
   print('MUSIC',music_theme,flush=True)
  if a.stack_guard:
   start=sy['__bss_end'];end=start+15
   for api in apis:
    if end<4096:api.command(f'WATCH SET 2 SRAM W {start} {end}')
    else:
     api.command(f'WATCH SET 2 SRAM W {start} 4095');api.command(f'WATCH SET 3 SRAM W 0 {end&4095}')
  if a.no_bots:
   for api in apis:api.command(f'WRITE_MEM SRAM {sy["mb_net_bot_mask"]} 0')
  if a.profile:
   for api in apis:api.command('PROFILE ON');api.command('PROFILE CLEAR')
  if 'mb_net_stage' in sy:
   for api in apis:api.command('MEM_TRACE ENABLE');api.command('MEM_TRACE CLEAR')
  def sample(i):
   snap=apis[i].command(f'READ_MEM SRAM {sy["roundtime"]} 2')
   return {'video_frames':snap['frame'],'round_ticks':int.from_bytes(bytes(snap['values']),'little'),'bot_mask':read(i,'mb_net_bot_mask')[0] if 'mb_net_bot_mask' in sy else None}
  def settle_gameplay():
   # PLAYING precedes StartMatch's blocking fade. Wait for both clients to
   # actually run 24 game ticks, independent of host scheduling or flash time.
   started=[sample(i)for i in range(2)]
   wait(lambda:all(started[i]['round_ticks']-sample(i)['round_ticks']>=24 for i in range(2)))
   settled=[sample(i)for i in range(2)]
   return [{'game_ticks':started[i]['round_ticks']-settled[i]['round_ticks'],'video_frames':settled[i]['video_frames']-started[i]['video_frames']}for i in range(2)]
  def pause_measurement():
   if paced:
    for api in apis:api.command('PAUSE')
  def advance_fields(count):
   # Under a saturated host, independent wall clocks can leave one AVR behind
   # its peer. Pace whole video fields together; every field still executes
   # the production cycle budget, UART model, music, rendering and bot work.
   for _ in range(count):
    for api in apis:api.command('RUN_FRAMES 1')
    deadline=time.monotonic()+10
    while True:
     snapshots=[api.command('GET_STATE')for api in apis]
     for i,snap in enumerate(snapshots):
      assert not snap['paused']or snap['run_frames_remaining']==0,('paced frame interrupted',i,snap,apis[i].command('WATCH HIT'),apis[i].command('RUN_STATUS'))
     if all(snap['paused']for snap in snapshots):break
     assert time.monotonic()<deadline,'paced field stalled'
     time.sleep(.001)
    # Let the private localhost Room service the completed serial requests
    # while neither emulated clock is running. This is a cycle-budget test,
    # not a measurement of WAN latency or real-time host scheduling.
    time.sleep(.003)
  def resume_measurement():
   if paced:
    for api in apis:api.command('RESUME')
  startup_settling=settle_gameplay()
  if a.warmup:time.sleep(a.warmup)
  pause_measurement()
  before=[sample(i)for i in range(2)]
  measured_at=time.monotonic()
  if paced:advance_fields(round(a.duration*60))
  else:time.sleep(a.duration)
  after=[sample(i)for i in range(2)]
  wall_seconds=time.monotonic()-measured_at
  resume_measurement()
  if 'mb_net_stage' in sy:
   for i,api in enumerate(apis):(out/f'timing-{i}.json').write_text(json.dumps(api.command('MEM_TRACE READ 0 4096'),indent=2))
  if a.profile:
   for i,api in enumerate(apis):(out/f'profile-{i}.json').write_text(json.dumps(api.command('PROFILE_TOP 1000 CYCLES'),indent=2))
  assert all(after[i]['video_frames']>before[i]['video_frames']for i in range(2)),('emulator stopped', [api.command('WATCH HIT')for api in apis])
  result={'passed':True,'rom_sha256':rom_sha256,'edition':'coproc' if a.coproc else ('midi' if a.midi else 'ex'),'map':a.first_map,'full_map_flash_verified':bool(a.first_map),'realtime':a.realtime,'warmup_seconds':a.warmup,'gameplay_hz':[60*(before[i]['round_ticks']-after[i]['round_ticks'])/(after[i]['video_frames']-before[i]['video_frames'])for i in range(2)],'before':before,'after':after,'states':[state(i)for i in range(2)]}
  result['startup_settling']=startup_settling
  result['instruction_profiling']=a.profile
  result['host_paced_fields']=paced
  result['wall_seconds']=wall_seconds
  result['video_fields_per_wall_second']=[(after[i]['video_frames']-before[i]['video_frames'])/wall_seconds for i in range(2)]
  (out/'initial-measurement.json').write_text(json.dumps(result,indent=2)+'\n')
  assert all(x['guistate']==0 and x['gamestate']&2 and not(x['gamestate']&64)for x in result['states']),('round ended during timing interval; shorten --duration',result['states'])
  assert all(hz>=59 for hz in result['gameplay_hz']),('initial map below full speed',a.first_map,result['gameplay_hz'])
  if a.stack_guard:
   result['stack_guard_bytes']=16
   result['stack_watch']=[api.command('WATCH HIT')for api in apis]
   assert all(not x['hit']for x in result['stack_watch']),result['stack_watch']
  assert all(not x['mb_net_error']for x in result['states'])
  if a.results:
   records=[]
   writes_before=[read(i,'mb_resident_writes')[0]for i in range(2)]if resident_rounds else None
   if resident_rounds:
    for api in apis:api.command(f'BREAK SET {sy["MbResidentHandoffStarted"]//2}')
   def paused(i):return apis[i].command('GET_STATE')['paused']
   for victory in range(1,4):
    sync_boundary()
    for i,api in enumerate(apis):
     assert read(i,'guistate')[0]==0,'expected active round for fixture'
     for player in range(1,4):
      api.command(f'WRITE_MEM SRAM {(sy["mb_pl"]+player*11)&4095} 255')
      api.command(f'WRITE_MEM SRAM {(sy["mb_pl"]+player*11+4)&4095} 255')
     for bomb in range(16):api.command(f'WRITE_MEM SRAM {(sy["mb_bm"]+bomb*7+6)&4095} 255')
    apis[0].command('RESUME');time.sleep(.35);apis[1].command('RESUME')
    if a.midi:
     if not resident_rounds:enter_overlay(29)
     else:wait(lambda:all(read(i,'guistate')[0]==128 for i in range(2)))
     result_loaded=[api.command('GET_STATE')['frame']for api in apis]
    wait(lambda:all(read(i,'guistate')[0]==128 and read(i,'uzenet_join_mask')[0]==1 for i in range(2)))
    result_ready=[api.command('GET_STATE')['frame']for api in apis] if a.midi else None
    ready_frames=[result_ready[i]-result_loaded[i]for i in range(2)] if a.midi else None
    if a.midi:
     # Start must be accepted promptly, independent of the 4.5-second trophy
     # stream. Include frontend graphics/fade work and polling tolerance.
     assert all(0<=n<=(135 if victory==3 else 110)for n in ready_frames),('result ignored START too long',victory,ready_frames)
    if a.midi:verify_image(a.first_map if resident_rounds else 29)
    if resident_rounds:assert [read(i,'mb_resident_writes')[0]for i in range(2)]==writes_before,'trophy invoked flash loader'
    assert all((read(i,'score')[0]&3)==victory for i in range(2))
    key(1-host,8)
    if victory<3:
     if a.midi and not resident_rounds:enter_overlay(a.first_map)
     wait(lambda:all(read(i,'guistate')[0]==0 and read(i,'gamestate')[0]&2 and not(read(i,'gamestate')[0]&64)for i in range(2)))
     if a.midi:verify_image(a.first_map)
    else:setup_ready()
    assert all(not read(i,'mb_net_error')[0]for i in range(2))
    records.append({'victory':victory,'remote_start_advanced_both':True,'returned_to_setup':victory==3,'frontend_to_input_frames':ready_frames})
    print('PASS shared trophy',victory,flush=True)
    (out/'results-progress.json').write_text(json.dumps(records,indent=2))
   result['three_victory_match']=records
   if resident_rounds:
    assert [read(i,'mb_resident_writes')[0]for i in range(2)]==writes_before
    verify_image(a.first_map)
    key(host,8);wait(lambda:all(read(i,'guistate')[0]==9 for i in range(2)))
    key(host,8)
    wait(lambda:all(read(i,'guistate')[0]==0 and read(i,'gamestate')[0]&2 for i in range(2)))
    verify_image(a.first_map)
    assert [read(i,'mb_resident_writes')[0]for i in range(2)]==writes_before
    assert all(not read(i,'score')[0]for i in range(2))
    for api in apis:api.command(f'BREAK CLEAR {sy["MbResidentHandoffStarted"]//2}')
    result['zero_flash_rounds_and_same_map_match']=True
    result['flash_write_counter_unchanged']=writes_before
    print('PASS zero flash across trophies, setup and same-map new match',flush=True)
  if a.sweep:
   # The first arena's guard was checked above. Its absolute SRAM range must
   # not remain armed across another image's differently sized BSS reset.
   if a.stack_guard:
    for api in apis:api.command('WATCH CLEAR 2');api.command('WATCH CLEAR 3')
   records=[]
   current=a.first_map
   def paused(i):return apis[i].command('GET_STATE')['paused']
   for target in list(range(current+1,29))+list(range(current+1)):
    sync_boundary()
    # A controlled test fixture enters setup at an equal exchange boundary;
    # this sweep does not claim to validate the physical pause/QUIT UI.
    for api in apis:
     api.command(f'WRITE_MEM SRAM {sy["guistate"]} 8')
     if 'gamestate' in sy:api.command(f'WRITE_MEM SRAM {sy["gamestate"]} 0')
     api.command('RESUME')
    setup_ready()
    key(host,8);wait(lambda:all(read(i,'guistate')[0]==9 for i in range(2)))
    key(host,128);key(host,8)
    enter_overlay(target)
    wait(lambda:all(apis[i].command(f'READ_MEM FLASH {slot+22} 1')['values']==[target] and read(i,'guistate')[0]==0 and read(i,'gamestate')[0]&2 for i in range(2)))
    startup_settling=settle_gameplay()
    pause_measurement()
    map_before=[sample(i)for i in range(2)]
    initial=int.from_bytes(bytes(read(0,'roundtime',2)),'little')
    if paced:advance_fields(122)
    else:wait(lambda:initial-int.from_bytes(bytes(read(0,'roundtime',2)),'little')>=120)
    map_after=[sample(i)for i in range(2)]
    resume_measurement()
    assert all(map_before[i]['round_ticks']-map_after[i]['round_ticks']>=120 for i in range(2)),('too few game ticks',target,map_before,map_after)
    map_hz=[60*(map_before[i]['round_ticks']-map_after[i]['round_ticks'])/(map_after[i]['video_frames']-map_before[i]['video_frames'])for i in range(2)]
    assert all(hz>=59 for hz in map_hz),('steady map below full speed',target,map_hz)
    snapshots=[state(i)for i in range(2)]
    assert all(not x['mb_net_error']for x in snapshots),snapshots
    expected=(image_root/f'{workprefix}{target}/resident.bin').read_bytes().ljust(61440,b'\xff')
    crcs=[api.command('GET_ROM_INFO')['live_flash_crc32']for api in apis]
    assert crcs==[zlib.crc32(expected)]*2,('flashed map CRC differs',target,crcs)
    previous=(image_root/f'{workprefix}{current}/resident.bin').read_bytes().ljust(61440,b'\xff')
    changed_pages=sum(previous[at:at+256]!=expected[at:at+256]for at in range(0,61440,256))
    written_pages=[read(i,'mb_resident_writes')[0]for i in range(2)]
    assert written_pages==[changed_pages]*2,('wrote more than changed pages',current,target,written_pages,changed_pages)
    if resident_rounds:verify_image(target)
    records.append({'map':target,'gameplay_hz':map_hz,'states':snapshots,'both_full_flash_CRCs_match':True,'logical_ticks_at_least':120,'startup_settling':startup_settling,'written_pages':written_pages,'expected_changed_pages':changed_pages})
    (out/'sweep-progress.json').write_text(json.dumps(records,indent=2))
    print('PASS online map',target,flush=True)
    current=target
   result['sweep']=records
  (out/'verification.json').write_text(json.dumps(result,indent=2)+'\n');print('PASS',result,flush=True)
 except Exception:
  for i,api in enumerate(apis):
   try:api.command(f'SCREENSHOT {out / ("failure-"+str(i)+".png")}');(out/f'failure-{i}.json').write_text(json.dumps({'state':state(i),'loader':{n:read(i,n)for n in ['mb_resident_error','mb_resident_target','mb_resident_writes']} if 'mb_resident_error' in sy else {},'watch':api.command('WATCH HIT'),'regs':api.command('READ_REGS'),'stack':api.command('STACK 200'),'serial':api.command('SERIAL_STATUS'),'esp':api.command('ESP_STATUS')},indent=2))
   except Exception:pass
  raise
 finally:
  for api in apis:api.close()
  for c in children:
   if c.poll()is None:c.terminate()
  for c in children:c.wait(timeout=10)
  for f in logs:f.close()
if __name__=='__main__':main()
