"""Check resident music parameters, combat SD inactivity and stack guard in native AVR."""
from pathlib import Path
import argparse,json,hashlib,os,re,socket,struct,subprocess,sys,time
R=Path(__file__).resolve().parents[1];W=R
p=argparse.ArgumentParser();p.add_argument('--editions',type=Path,default=R/'default/editions');p.add_argument('--output',type=Path,default=R/'build/resident-native-music');p.add_argument('--emulator',type=Path,default=Path('/home/datastream/dev/cuzebox-ex/cuzebox'));args=p.parse_args();O=args.output.resolve();O.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
layout=json.loads((R/'data/platform-layout.json').read_text());region=next(r for r in layout['regions'] if r['name']=='music');score_base,score_bytes=region['address'],region['bytes']
# Expand the old streamed catalog only as an independent test oracle.
stream=(R/'data/BARB-SID.DAT').read_bytes();catalog=json.loads((R/'data/sid-catalog.json').read_text());offset=catalog['tracks'][1]['begin'];remaining=0;params=bytearray(15);phase=466;expected_frames=bytearray()
for _ in range(128):
 if not remaining:
  remaining,mask=struct.unpack_from('<HH',stream,offset);offset+=4;assert remaining
  for i in range(15):
   if mask&(1<<i):params[i]=stream[offset];offset+=1
 phase+=293;duration=39
 if phase>=933:phase-=933;duration+=1
 assert remaining>=duration;remaining-=duration;expected_frames.append(duration);expected_frames.extend(params)

state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0];fields={};size=0
for t,n in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):c={'s8':1,'s16':2,'u16':2,'s32':4}[t];fields[n]=(size,c);size+=c
reports=[]
for edition in ('original','public'):
 D=args.editions.resolve()/edition;rom_name='BARBCENS.UZE' if (D/'BARBCENS.UZE').exists() else 'BARBARIN.UZE';out=O/edition;out.mkdir(parents=True,exist_ok=True);(out/rom_name).write_bytes((D/rom_name).read_bytes());(out/'config.cfg').write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
 sym={v[-1]:int(v[0],16)&65535 for l in (D/'Barbarian.sym').read_text().splitlines() if len(v:=l.split())==3}
 assert 'SidDiskRead' not in sym and 'SidRead' not in sym
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 proc=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--config',str((out/'config.cfg').resolve()),'--api-port',str(port),str((out/rom_name).resolve())],cwd=out,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 api=None
 try:
  for _ in range(100):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api
  def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def read(n,c=1):return int.from_bytes(api.memory('SRAM',sym[n],c),'little')
  def write(n,v,c=1):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v.to_bytes(c,'little'))))
  def fixture(**changes):
   vals=dict(frame=1000,temps=1000,chrono=1000,partie=2,jeu=1,xA=12,xB=25,yFA=15,yFB=15,sens=6,vieA=12,vieB=12,lancerfin=1,chronometre=45,reftemps=1000,reftempsB=1000,xSPRt=400);vals.update(changes);data=bytearray(size)
   for n,v in vals.items():at,c=fields[n];data[at:at+c]=v.to_bytes(c,'little',signed=v<0)
   api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,data)))
  # First producer call occurs after score and effects are fully loaded.
  run('ResidentMusicFrame');expected=expected_frames
  for frame in range(128):
   api.command('STEP_OUT');api.wait();regs=api.command('READ_REGS');actual=bytes([regs['regs'][24]])+api.memory('SRAM',sym['sidParameters'],15)
   assert actual==expected[frame*16:frame*16+16],(edition,frame,list(actual),list(expected[frame*16:frame*16+16]))
   if frame!=127:run('ResidentMusicFrame')
  score=bytes().join(api.memory('SPIRAM',score_base+i,min(256,score_bytes-i)) for i in range(0,score_bytes,256));assert score==(W/'data/BARB-SCORE.DAT').read_bytes()
  api.frames(600);write('barbFrontend',0);run('BarbarianTick');fixture(GOTOU=8,decorS=2);run('BarbarianReadInput');fixture()
  # Arm a guard above static state; paint unused stack space for observed high-water.
  regs=api.command('READ_REGS');bottom=sym['__bss_end'];top=regs['sp']-16;assert top>bottom
  for at in range(bottom,top,128):api.command(f'WRITE_MEM SRAM {at&4095} '+' '.join(['165']*min(128,top-at)))
  api.command(f'WATCH SET 0 SRAM W {bottom&4095} {(bottom+63)&4095}')
  write('audio_music_underruns',0);write('audio_sfx_underruns',0,2)
  api.command('PROFILE OFF');api.command('PROFILE CLEAR');api.command('PROFILE ON')
  # Stable two-player combat, no input and no requested scene transitions.
  api.frames(1200);api.command('PROFILE OFF')
  hits={n:api.command(f'READ_PROFILE {sym[n]//2} 1')['samples'][0]['hits'] for n in ('pf_read','pf_lseek','LoadBG','ResidentMusicFrame','BarbarianDisplayFrame','BarbarianRenderFrame','BloodUpdate','SidPrepare','SidGenerate','ScoreEmit','advance','flush_span','update_rate') if n in sym}
  chunk_hits={}
  if 'SidPrepare' in sym:
   owner=None
   for line in (D/'Barbarian.lss').read_text().splitlines():
    header=re.match(r'^[0-9a-f]+ <([^>]+)>:',line)
    if header:owner=header[1]
    # Aliases can change objdump's printed name; compare the linked address.
    call=re.match(r'^\s*([0-9a-f]+):.*\b(?:r?call)\b.*;\s*0x([0-9a-f]+)',line)
    if call and int(call[2],16)==sym['SidGenerate'] and owner in ('SidPrepare','AudioRefillMusic'):
     chunk_hits[owner]=chunk_hits.get(owner,0)+api.command(f'READ_PROFILE {int(call[1],16)//2} 1')['samples'][0]['hits']
   assert sum(chunk_hits.values())==hits['SidGenerate'],chunk_hits
  ahead={'ready':(read('sidAheadHead')-read('sidAheadTail'))&127,'capacity':127} if 'sidAheadHead' in sym else None
  flags={'music':read('audio_music_underruns'),'sfx':list(api.memory('SRAM',sym['audio_sfx_underruns'],2))}
  print(edition,'native status',hits,flags,'sp',api.command('READ_REGS')['sp'],flush=True)
  assert hits['pf_read']==hits['pf_lseek']==hits['LoadBG']==0,hits
  assert hits['ResidentMusicFrame']>5000,hits
  assert flags['music']==0,flags
  canary=api.memory('SRAM',bottom,top-bottom);changed=[i for i,x in enumerate(canary) if x!=165];margin=min(changed) if changed else top-bottom
  assert margin>=64,margin
  assert bytes().join(api.memory('SPIRAM',score_base+i,min(256,score_bytes-i)) for i in range(0,score_bytes,256))==score
  row=dict(edition=edition,sha256=hashlib.sha256((D/rom_name).read_bytes()).hexdigest(),native_parameter_frames_exact=128,captured_video_fields=1200,profile_hits=hits,underruns=flags,observed_stack_clearance=margin,score_unchanged=True,ahead=ahead,generation_chunks=chunk_hits);reports.append(row);print(row,flush=True)
 finally:
  if api:api.close()
  proc.terminate();proc.wait(timeout=10)
(O/'results.json').write_text(json.dumps(reports,indent=2)+'\n')
