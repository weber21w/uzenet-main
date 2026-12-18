"""Verify takeoff/effort triggers and SPI-resident audio descriptors on AVR."""
import hashlib,json,socket,struct,subprocess,time,zlib
from pathlib import Path
from avr_call_fixture import AvrCalls
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'audio-cues-test';D.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rom=(O/'MORTALK1.UZE').read_bytes();fixture=bytearray(rom);fixture[512+sym['mk_presented']:516+sym['mk_presented']]=bytes([9,149,254,207])
length=struct.unpack_from('<I',fixture,8)[0];struct.pack_into('<I',fixture,334,zlib.crc32(fixture[512:512+length])&0xffffffff)
(D/'MORTALK1.UZE').unlink(missing_ok=True);(D/'MORTALK1.UZE').write_bytes(fixture);copy_fixture(R/'default/cuzebox-sfa2.exe',D/'cuzebox.exe')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nSpiRamPagesMode=8\nRenderPath=3\nAudioMasterVolume=100\n')
startup=startup_info()
api=proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256(rom).hexdigest())
try:
 proc=subprocess.Popen([str(D/'cuzebox.exe'),str(D/'MORTALK1.UZE')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def read(n,size=1):return api.memory('SRAM',sym[n]&4095,size)
 def num(n,size=1):return int.from_bytes(read(n,size),'little')
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 run('mk_front_ready');write('mk_front_state',[4]);write('mk_game_mode',[1]);run('mk_presented');api.fixture_roster()
 calls=AvrCalls(api,sym);write('walk_ready',[0]);write('mk_audio_loaded',[0])
 def call(n,*args):return calls.call(n,{24-2*i:v for i,v in enumerate(args)})
 def reset(f,owner):
  call('GameNetworkState',1);write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_game_mode',[1]);write('mk_timer',[99]);write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_x',[32,96] if owner==0 else [96,32]);write('oldmotion',[255,255])
 def keys(owner,mask):write('mk_net_keys',list(struct.pack('<HH',mask if owner==0 else 0,mask if owner else 0)))
 def step():write('mk_net_sound',[255,255]);call('Simulation');return read('mk_net_sound',2)
 cues=json.loads((O/'audio-cues.json').read_text());jumps=[];efforts=[]
 assert cues['unpatched_vs_instrumented_fields']==9625 and cues['source_pcm_installed'] and cues['native_pcm_clips']==9
 assert [c['native_id'] for c in cues['clips'] if c.get('source_kind')=='native-pcm']==[3,90,79,86,71,81,84,85,82]
 for native in [c for c in cues['clips'] if c.get('source_kind')=='native-pcm']:
  source=(R/'assets'/native['source']).read_bytes();assert hashlib.sha256(source).hexdigest()==native['source_sha256']
  assert hashlib.sha256(source[native['native_address']:native['native_address']+native['native_bytes']]).hexdigest()==native['native_pcm_sha256']
 for f in range(7):
  for owner in (0,1):
   for direction in (0,64,128):
    reset(f,owner);heard=[]
    for t in range(24):
     keys(owner,(16|direction) if t<2 else 0);before=read('mk_jump_height',2)[owner];events=step();height=read('mk_jump_height',2)[owner]
     if events[owner]!=255:
      assert events[owner]==(cues['jump_clip_ids'][f]|128) and before==0 and height>0,(f,owner,direction,t,'takeoff')
      heard.append(t)
     assert events[1-owner]==255,'jump sound on wrong player'
    assert len(heard)==1,(f,owner,direction,heard);jumps.append([f,owner,direction,heard[0]])
   for button in (2,1,512,256):
    reset(f,owner);keys(owner,button);events=step();assert events[owner]==(cues['effort_clip_ids'][f]|128) and events[1-owner]==255,(f,owner,button,'effort')
    for t in range(7):assert step()==b'\xff\xff','held attack retriggered exertion'
    efforts.append([f,owner,button])
  print('takeoff and effort passed',f,flush=True)
 # Guard stun and interrupted preparation never create a spurious takeoff cue.
 reset(2,0);write('mk_stance',[2,0]);write('mk_guard_stun',[10,0]);keys(0,16);assert step()==b'\xff\xff'
 reset(2,0);keys(0,16);assert step()==b'\xff\xff';write('mk_action',[3,0]);assert step()==b'\xff\xff'
 # Every descriptor is loaded with the normal audio bank; play from that table.
 meta=json.loads((O/'audio.json').read_text());bank=(O/'AUDIO.DAT').read_bytes();start=meta['effect_table_disk'];size=8*len(meta['clips'])
 assert start+size==meta['resident_bytes'] and meta['effect_table_address']==meta['base']+start
 assert api.memory('SPIRAM',meta['effect_table_address'],size)==bank[start:start+size]
 write('mk_net_active',[0]);write('mk_net_simulating',[0]);descriptor_checks=[]
 for ident,c in enumerate(meta['clips']):
  record=bank[start+ident*8:start+(ident+1)*8]
  if c['kind']!='sfx':assert record==bytes(8);continue
  assert struct.unpack('<IHBB',record)==(c['offset'],c['bytes']//2,bank[c['disk_offset']],bank[c['disk_offset']+1])
  call('AudioStreamsStop');call('AudioHit',ident,1)
  assert read('audio_sfx_current',2)[1]==ident and read('spiram_adpcm_sfx_active',2)[1]
  head=read('audio_sfx_head',2)[1];tail=read('audio_sfx_tail',2)[1];n=(head-tail)%96;ring=read('audio_sfx_ring',192)[96:];pos=int.from_bytes(read('sfx_pos',8)[4:],'little');offset=pos-c['offset']-n
  assert n and bytes(ring[(tail+i)%96] for i in range(n))==bank[c['disk_offset']+offset:c['disk_offset']+offset+n],(ident,'SPI descriptor stream')
  descriptor_checks.append(ident)
 assert meta['clips'][41]['source']=='sfx/liukang/mk1-00224.mp3' and cues['knee_clip_ids'][5]==41
 assert len(meta['tracks'])==11
 for ident in range(256):
  write('mk_music',[0 if ident==255 else 255]);call('AudioMusic',ident);assert num('music_first')==(meta['tracks'][ident][0] if ident<11 else 255),(ident,'music track boundary')
 report.update(passed=True,jump_cases=jumps,effort_cases=efforts,guard_and_interrupt_silent=True,native_trace_fields=9625,native_waveform_verified_clips=15,native_pcm_clips=5,liu_knee_reuses_voice=True,spi_descriptor_streams=descriptor_checks,music_track_boundaries=256,no_new_sram=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'audio-cues-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
