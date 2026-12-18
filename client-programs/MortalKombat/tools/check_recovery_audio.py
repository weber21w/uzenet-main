"""Check source PCM, lossless bank relocation and timed/corrected recovery audio."""
import hashlib,json,socket,struct,subprocess,tempfile,shutil,zlib,time
from pathlib import Path
from avr_call_fixture import AvrCalls
from capture_reference import EXPECTED
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from pose_preservation import compare

R=Path(__file__).resolve().parents[1];O=R/'build/actors';B=O/'recovery-audio-opt/baseline';D=O/'recovery-audio-test';D.mkdir(exist_ok=True)
sha=lambda b:hashlib.sha256(b).hexdigest()
rom=(O/'MORTALK1.UZE').read_bytes();report=dict(passed=False,rom_sha256=sha(rom))
meta=json.loads((O/'assets.json').read_text());patch=meta['native_recovery_audio'];data=(O/'MK.DAT').read_bytes();before=bytearray((B/'MK.DAT').read_bytes())
assert before[patch['address']]==patch['old'];before[patch['address']]=patch['new']
if meta.get('native_torpedo_partial'):
 import numpy as np
 from pose_preservation import allow_torpedo_partial
 prior=O/'torpedo-partial-opt/baseline';assert bytes(before)==(prior/'MK.DAT').read_bytes(),'Historical audio change exceeded the measured nibble'
 allowed=np.zeros(len(data),bool)
 for a,z in json.loads((prior/'assets.json').read_text())['packed_free_spans']:allowed[a:z]=True
 allow_torpedo_partial(allowed,meta)
 from pose_preservation import allow_sonya_moves
 allow_sonya_moves(allowed,meta)
 assert not np.any((np.frombuffer(bytes(before),np.uint8)!=np.frombuffer(data,np.uint8))&~allowed),'Unaccounted later asset change'
 assert data[patch['address']]==patch['new']
else:assert bytes(before)==data,'Only the measured sound nibble may change'
assert compare(B,O)==3668 and compare(B,O,green=True)==484
audio=json.loads((O/'audio.json').read_text());old=json.loads((B/'audio.json').read_text());bank=(O/'AUDIO.DAT').read_bytes();oldbank=(B/'AUDIO.DAT').read_bytes()
assert len(audio['clips'])==69 and len(old['clips'])==64
for prior,current in zip(old['clips'],audio['clips']):
 if current['name']=='rush-sub-zero':assert current['trim_end_seconds']==1.35;continue
 assert current['name']==prior['name'] and current['bytes']==prior['bytes'] and current['pcm_sha256']==prior['pcm_sha256']
 assert oldbank[prior['disk_offset']:prior['disk_offset']+prior['bytes']]==bank[current['disk_offset']:current['disk_offset']+current['bytes']],('Encoded audio changed',current['name'])
source=next((R/'assets').glob('*.md')).read_bytes();assert sha(source)==EXPECTED
a,n,period=struct.unpack_from('>IHH',source,0x281c50+71*8);a&=0xffffff
cue=json.loads((O/'audio-cues.json').read_text())['clips'][19]
assert (cue['runtime_id'],cue['native_id'],cue['native_address'],cue['native_bytes'],cue['native_period'])==(64,71,a,n,period)
assert (n,period, cue['native_rate'])==(7053,106,8000) and sha(source[a:a+n])==cue['native_pcm_sha256']
ref=json.loads((O/'sweep-recovery-reference.json').read_text())['cases'][4];native=next(e for e in ref['events'] if e['sound']==71)
assert native['field']-ref['contact']==17 and native['bank']>>9==71 and native['bank']&255==a>>15
assert audio['clips'][45]['offset']<audio['effect_table_address'] and audio['clips'][64]['offset']>=audio['cues_slot']
boss=json.loads((O/'bosses.json').read_text());assert audio['cues_slot']>=boss['base']+max(4*69632,(O/'REPTILE.DAT').stat().st_size,(O/'BOSSES.DAT').stat().st_size)
assert audio['cues_slot']+audio['cues_bytes']<=meta['punch_extra']['slot']
world=json.loads((O/'world-fast.json').read_text());assert audio['end']<=world['slot'] and world['slot']+max(s['bytes'] for s in world['stages'])<=61*65536-16384
with tempfile.TemporaryDirectory(prefix='mk-recovery-audio-') as tmp:
 target=Path(tmp)
 for name in ('assets.json','MK.DAT','audio-cues.json','sweep-recovery-reference.json','sweep-recovery-layout.json'):shutil.copy2(O/name,target/name)
 from install_recovery_audio import generate
 expected={p.name:sha(p.read_bytes()) for p in target.iterdir()}
 for _ in range(2):generate(target);assert expected=={p.name:sha(p.read_bytes()) for p in target.iterdir()}
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
fixture=bytearray(rom);fixture[512+sym['mk_presented']:516+sym['mk_presented']]=bytes([9,149,254,207]);length=struct.unpack_from('<I',fixture,8)[0];struct.pack_into('<I',fixture,334,zlib.crc32(fixture[512:512+length])&0xffffffff)
(D/'MORTALK1.UZE').unlink(missing_ok=True);(D/'MORTALK1.UZE').write_bytes(fixture);copy_fixture(R/'default/cuzebox-sfa2.exe',D/'cuzebox.exe')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nSpiRamPagesMode=8\nRenderPath=3\nAudioMasterVolume=100\n')
api=proc=None
try:
 proc=subprocess.Popen([str(D/'cuzebox.exe'),str(D/'MORTALK1.UZE')],cwd=D,startupinfo=startup_info(),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def read(n,size=1):return api.memory('SRAM',sym[n]&4095,size)
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 run('mk_front_ready');write('mk_front_state',[4]);write('mk_game_mode',[1]);run('mk_presented');api.fixture_roster()
 # Verify real loaded bytes after graphics, audio, cues and throw caches coexist.
 for ident in (45,64,65,68):
  c=audio['clips'][ident];assert api.memory('SPIRAM',c['offset'],c['bytes'])==bank[c['disk_offset']:c['disk_offset']+c['bytes']],('Loaded cue bytes',ident)
 calls=AvrCalls(api,sym);write('walk_ready',[0]);write('mk_audio_loaded',[0])
 binary=(O/'MK.bin').read_bytes();ranges=[(int.from_bytes(binary[sym['net_state']+i*3:sym['net_state']+i*3+2],'little')&4095,binary[sym['net_state']+i*3+2]) for i in range(binary[sym['net_state_count']])]
 def state():
  ram=api.memory('SRAM',0,4096);return b''.join(ram[a:a+n] for a,n in ranges)
 def reset(owner,face,morph):
  calls.call('GameNetworkState',{24:1})
  for n,v in dict(mk_net_active=[1],mk_net_simulating=[1],mk_net_hold=[0],mk_game_mode=[1],mk_timer=[99],mk_fighter=[4,4],mk_roster=[8 if morph and i==owner else 4 for i in range(2)],mk_morph=[int(morph and i==owner) for i in range(2)],mk_x=[20,80],attack_facing=[face,face],mk_action=[4 if i==owner else 0 for i in range(2)],mk_skill_step=[4 if i==owner else 0 for i in range(2)],mk_net_sound=[255,255]).items():write(n,v)
 def step():write('mk_net_sound',[255,255]);calls.call('Simulation');return read('mk_net_sound',2)
 cases=[];replays=0;interruptions=[]
 for owner in (0,1):
  for face in (0,1):
   for morph in (False,True):
    reset(owner,face,morph);heard=[];effects=read('audio_effects',2)
    for field in range(ref['fields']):
     calls.call('GameRollbackState',{24:0,22:0});event=step();expected=state();calls.call('GameRollbackState',{24:0,22:1});assert step()==event and state()==expected and read('audio_effects',2)==effects;replays+=1
     want=189 if field==4 else 192 if field==17 else 255
     assert event[owner]==want and event[1-owner]==255,('Timed recovery sound',owner,face,morph,field,list(event))
     if event[owner]!=255:heard.append([field,event[owner]&127])
    assert read('mk_action',2)[owner]==0 and heard==[[4,61],[17,64]]
    for _ in range(4):assert step()==b'\xff\xff','Recovery sound repeated after completion'
    cases.append([owner,face,morph,heard])
   for cutoff in (0,4,16):
    reset(owner,face,False)
    for _ in range(cutoff):step()
    write('mk_action',[14 if i==owner else 0 for i in range(2)]);write('mk_stun',[60,60])
    for _ in range(24):assert step()[owner]!=192,'Interrupted recovery played a stale cue'
    interruptions.append([owner,face,cutoff])
 report.update(passed=True,native_pcm_sha256=cue['native_pcm_sha256'],source_field=17,source_period=106,preserved_encoded_clips=63,preserved_pose_facings=3668,preserved_green_facings=484,only_measured_sound_nibble_changed=True,storage_idempotent=True,loaded_clips=[45,64],avr_cases=cases,corrected_field_replays=replays,interruption_cases=interruptions,snapshot_bytes=sum(n for a,n in ranges))
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True);(O/'recovery-audio-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
