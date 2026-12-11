import sys,subprocess,tempfile,socket,json
from pathlib import Path
from collections import Counter
symbols={}
flash_symbols={}
for line in subprocess.check_output(['avr-nm',str(Path(__file__).resolve().parents[1]/'default/UzenetRadio.elf')],text=True).splitlines():
 f=line.split()
 if len(f)==3:
  symbols[f[2]]=int(f[0],16)&4095
  if f[1] in ('t','T'):flash_symbols[f[2]]=int(f[0],16)
sys.path.insert(0,str(Path(sys.argv[2]).resolve()/'tools'))
from cuzebox_api import CUzeBoxApi
root=Path(__file__).resolve().parents[1]
# The real mixer selects its cadence before the kernel starts interrupts.
# Check the linked AVR jump/signature/complement, independently of C macros.
rom=(root/'default/UN_RADIO.UZE').read_bytes()
init=flash_symbols['radio_mixer_early_init']
assert rom[512+init:512+init+10]==bytes.fromhex('04c055434848860379fc')
assert init<flash_symbols['Initialize'] and init<flash_symbols['main']
s=socket.socket();s.bind(('127.0.0.1',0));port=s.getsockname()[1];s.close()
out=root/'build/rate-clock';out.mkdir(parents=True,exist_ok=True)
with tempfile.TemporaryDirectory() as d:
 cfg=Path(d)/'cfg';cfg.write_text('ResidentBootloader=0\nRenderPath=3\nSerialRoute="0"\nEspEmulationModel="0"\n')
 with (out/'emulator.log').open('w') as log:
  proc=subprocess.Popen([str(Path(sys.argv[1]).resolve()),'--headless','--paused','--config',str(cfg),'--api-port',str(port),str(root/'default/UN_RADIO.UZE')],cwd=d,stdout=log,stderr=log)
  api=CUzeBoxApi(port=port)
  try:
   api.wait_ready(20);api.command('RUN_FRAMES 60');api.wait_run_complete(20)
   assert api.command('AUDIO_SCOPE STATUS')['source_rate']==47202,'Host missed mixer cadence hint'
   # Force a sub-tile cursor alignment using all four compositor RAM tiles.
   # This catches the zero-count padding-loop wrap in the renderer prologue.
   for name in ('mouse_cell_accum_x','mouse_cell_accum_y'):
    api.command(f'WRITE_MEM SRAM {symbols[name]} 1 0')
   api.command('RUN_FRAMES 4');api.wait_run_complete(15)
   assert api.command(f'READ_MEM SRAM {symbols["free_tile_index"]} 1')['values']==[4]
   api.command('AUDIO_DEBUG ENABLE');api.command('AUDIO_DEBUG CLEAR')
   api.command('LOGIC_TRACE MASK 4');api.command('LOGIC_TRACE CLEAR');api.command('LOGIC_TRACE ENABLE')
   api.command('RUN_FRAMES 4');state=api.wait_run_complete(15)
   api.command('LOGIC_TRACE DISABLE')
   info=api.command('AUDIO_DEBUG STATUS');events=[]
   for seq in range(info['first_seq'],info['first_seq']+info['count'],128):events+=api.command(f'AUDIO_DEBUG READ {seq} 128')['events']
   assert all(z['seq']==x['seq']+1 for x,z in zip(events,events[1:])), 'Incomplete API trace'
   gaps=Counter((b['cycle']-a['cycle'])&0xffffffff for a,b in zip(events,events[1:]))
   print('Audio writes:',info['event_total'],'intervals:',dict(gaps),flush=True)
   trace=api.command('LOGIC_TRACE STATUS');edges=[]
   for seq in range(trace['first_seq'],trace['first_seq']+trace['count'],256):edges+=api.command(f'LOGIC_TRACE READ {seq} 256')['events']
   widths=Counter();fall=None
   for e in edges:
    if e['type']!='SYNC':continue
    if not e['value']:fall=e['abs_cycle']
    elif fall is not None:widths[(e['abs_cycle']-fall)&0xffffffff]+=1;fall=None
   periods=Counter();previous=None
   for e in edges:
    if e['type']=='SYNC' and not e['value']:
     if previous is not None:periods[(e['abs_cycle']-previous)&0xffffffff]+=1
     previous=e['abs_cycle']
   (out/'audio.json').write_text(json.dumps(events,indent=2))
   (out/'sync.json').write_text(json.dumps(edges,indent=2))
   print('SYNC',dict(widths),dict(periods),flush=True)
   assert info['event_total']==4*786,info
   assert all(e['value']==128 for e in events),'Non-silent idle output'
   assert set(gaps).issubset(set(range(603,611))),gaps
   assert set(widths)=={68,136,774},widths
   assert set(periods)=={910,1820},periods
   print('PASS: three PCM slots per line, VSYNC cadence, silence and unchanged sync',dict(widths),dict(periods),flush=True)
   (out/'audio.json').write_text(json.dumps(events,indent=2));(out/'sync.json').write_text(json.dumps(edges,indent=2))
   (out/'summary.json').write_text(json.dumps(dict(audio=info,gaps=dict(gaps),widths=dict(widths)),indent=2))
  finally:
   try:api.command('QUIT')
   except:pass
   api.close()
   try:proc.wait(5)
   except:proc.kill();proc.wait()
