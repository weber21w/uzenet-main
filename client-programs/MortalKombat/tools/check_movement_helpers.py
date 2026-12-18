"""Compare assembly movement helpers to recorded pre-change C routine results.

The baseline ROM executes the same deterministic SRAM-only vectors. This checks
integer clipping, animation boundary decisions and cache phase behavior without
duplicating those implementations as a Python oracle.
"""
import argparse,hashlib,json,random,socket,struct,subprocess,time,zlib
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from avr_call_fixture import AvrCalls

R=Path(__file__).resolve().parents[1];O=R/'build/actors'
parser=argparse.ArgumentParser();parser.add_argument('--record-baseline',type=Path);args=parser.parse_args()
source=args.record_baseline or O;D=O/('movement-helper-baseline-test' if args.record_baseline else 'movement-helper-test');D.mkdir(exist_ok=True)
refpath=O/'movement-helper-reference.json'
sym={p[-1]:int(p[0],16) for l in (source/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rom=(source/'MORTALK1.UZE').read_bytes();fixture=bytearray(rom)
fixture[512+sym['main']:516+sym['main']]=bytes([9,149,254,207])
size=struct.unpack_from('<I',fixture,8)[0];struct.pack_into('<I',fixture,334,zlib.crc32(fixture[512:512+size])&0xffffffff)
(D/'MORTALK1.UZE').unlink(missing_ok=True);(D/'MORTALK1.UZE').write_bytes(fixture)
copy_fixture(R/'default/cuzebox-sfa2.exe',D/'cuzebox.exe')
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nSpiRamPagesMode=8\nRenderPath=3\nAudioMasterVolume=0\n')

vectors=[]
def add(fn,registers,state,outputs):vectors.append(dict(fn=fn,registers=registers,state=state,outputs=outputs))
for i in (0,1):
 for stance in range(1,5):
  for dx in (-24,0,24):
   for enter in (0,1):
    state=dict(mk_stance=[stance,stance],jump_dx=[dx&255]*2,jump_action=[4,5],mk_endurance_entering=[enter])
    add('MovementAction',{24:i},state,{})
rng=random.Random(11012026)
for i in (0,1):
 for x in (0,1,16,55,111,112,255):
  for amount in (-128,-24,-1,0,1,24,127):
   add('MoveFraction',{24:i,22:amount&255},dict(mk_x=[x,x],position_fraction=[rng.choice([0,1,15])]*2,mk_endurance_entering=[0],mk_entrance_x=[0,0]),dict(mk_x=2,position_fraction=2,mk_entrance_x=2))
for entrance in (-624,-1,0,1,1792,2416):
 for amount in (-128,-18,0,18,127):
  add('MoveFraction',{24:1,22:amount&255},dict(mk_x=[16,112],position_fraction=[3,7],mk_endurance_entering=[1],mk_entrance_x=list(struct.pack('<h',entrance))),dict(mk_x=2,position_fraction=2,mk_entrance_x=2))
for f in range(7):
 for i in (0,1):
  for direction in (-1,1):
   for positions in ([32,80],[80,32],[56,56]):
    for phase in (0,7,8,31,48,61):
     facing=positions[i]>positions[1-i] or (i and positions[i]==positions[1-i]);action=2 if ((direction<0)==facing) else 1
     state=dict(mk_x=positions,position_fraction=[5,11],mk_fighter=[f,f],oldfighter=[f,f],oldmotion=[action,action],sample=[phase,phase],mk_endurance_entering=[0])
     add('WalkMove',{24:i,22:direction&255},state,dict(mk_x=2,position_fraction=2))
   for mismatch in ('oldfighter','oldmotion'):
    state=dict(mk_x=[32,80],position_fraction=[5,11],mk_fighter=[f,f],oldfighter=[f,f],oldmotion=[1,2],sample=[48,48],mk_endurance_entering=[0]);state[mismatch]=[255,255]
    add('WalkMove',{24:i,22:direction&255},state,dict(mk_x=2,position_fraction=2))
for f in (0,1,2,3,4,5,6,7,8,255):
 for i in (0,1):
  for stance in (1,2,3,4):
   for tick,done in ((0,0),(1,0),(6,0),(255,0),(0,1)):
    step=rng.choice((0,2,44,49,255));duration=rng.choice((0,1,2,7))
    state=dict(mk_fighter=[f,f],mk_stance=[stance,stance],jump_dx=[24,232],jump_action=[4,5],mk_endurance_entering=[rng.randrange(2)],mk_contact_hold=[0,0],mk_movement_step=[step,step],mk_movement_tick=[tick,tick],mk_movement_done=[done,done],movement_current=list(struct.pack('<HBB',0x3456,duration,157))*2)
    # High cursors now encode the contact fall, outside the old C contract.
    if tick&128:continue
    add('MovementPose',{24:i},state,dict(mk_movement_step=2,mk_movement_tick=2,mk_movement_done=2,mk_contact_hold=2,movement_current=8))
for i in (0,1):
 for positions in ([0,112],[112,0],[56,56],[255,0],[0,255]):
  for keys in (0,64,128,192,0xff00,0xff40,0xff80,0xffff):
   add('BackHeld',{24:i,22:keys&255,23:keys>>8},dict(mk_x=positions),{})

baseline=None if args.record_baseline else json.loads(refpath.read_text())
if baseline:assert baseline['vectors']==json.loads(json.dumps(vectors)),'Changed vectors require a new C reference recording'
startup=startup_info()
api=proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256(rom).hexdigest());results=[];cycles={}
try:
 # Boot production before loading the ICALL trampoline paused; Z is not
 # initialized for test calls until the API supplies the target registers.
 proc=subprocess.Popen([str(D/'cuzebox.exe'),str(source/'MORTALK1.UZE')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 # Start the private main trampoline from a known paused reset.
 api.command('LOAD_ROM WAIT '+str(D/'MORTALK1.UZE'))
 api.command(f'RUN_TO {sym["main"]//2}');api.wait()
 def write(n,data):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,data)))
 for name in ('walk_ready','mk_audio_loaded','mk_net_active'):write(name,[0])
 calls=AvrCalls(api,sym);canaries={2:82,10:103,17:109,28:117,29:121}
 for number,v in enumerate(vectors):
  for name,data in v['state'].items():write(name,data)
  registers={int(k):value for k,value in v['registers'].items()}
  result=calls.call(v['fn'],{**registers,**canaries});regs=result['regs']
  assert regs[1]==0 and all(regs[k]==value for k,value in canaries.items()),(number,v['fn'],'AVR ABI')
  memory=api.memory('SRAM',0,4096)
  output={name:list(memory[sym[name]&4095:(sym[name]&4095)+size]) for name,size in v['outputs'].items()}
  if v['fn'] in ('MovementAction','BackHeld'):output['return']=[regs[24]]
  if v['fn']=='MovementPose':output['return']=regs[24:26]
  if baseline:assert output==baseline['results'][number],(number,v,output,baseline['results'][number])
  results.append(output);cycles.setdefault(v['fn'],[]).append(result['elapsed_cycles'])
  if number%250==0:print(number,v['fn'],flush=True)
 if args.record_baseline:
  refpath.write_text(json.dumps(dict(baseline_rom_sha256=report['rom_sha256'],vectors=vectors,results=results),indent=2))
  report.update(passed=True,recording_only=True,cases=len(vectors))
 else:
  report.update(passed=True,baseline_rom_sha256=baseline['baseline_rom_sha256'],cases=len(vectors),counts={name:len(values) for name,values in cycles.items()},abi_preserved=True,mean_cycles={name:sum(values)/len(values) for name,values in cycles.items()})
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)
 if not args.record_baseline:(O/'movement-helpers-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
