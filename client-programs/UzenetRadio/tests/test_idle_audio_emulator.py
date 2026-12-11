"""Check disconnected Radio PCM and every OCR2A write using CUzeBox.\nNo services or credentials are used.\n"""
import sys,subprocess,tempfile,socket,json,time
from pathlib import Path
if len(sys.argv) != 3:
 raise SystemExit('usage: test_idle_audio_emulator.py EMULATOR EMULATOR_SOURCE')
emulator=Path(sys.argv[1]).resolve()
sys.path.insert(0,str(Path(sys.argv[2]).resolve()/'tools'))
from cuzebox_api import CUzeBoxApi
root=Path(__file__).resolve().parents[1]
out=root/'build/idle-audio';out.mkdir(parents=True,exist_ok=True)
symbols={}
for line in subprocess.check_output(['avr-nm',str(root/'default/UzenetRadio.elf')],text=True).splitlines():
 f=line.split()
 if len(f)==3:symbols[f[2]]=(int(f[0],16)&4095,{'mix_buf':1048,'mix_pos':2,'mix_bank':1}.get(f[2],1))
s=socket.socket();s.bind(('127.0.0.1',0));port=s.getsockname()[1];s.close()
with tempfile.TemporaryDirectory() as d:
 config=Path(d)/'idle.cfg';config.write_text('ResidentBootloader=0\nRenderPath=3\nSpiRamPagesMode=8\nSerialRoute="0"\nEspEmulationModel="0"\n')
 with (out/'emulator.log').open('w') as log:
  proc=subprocess.Popen([str(emulator),'--headless','--paused','--config',str(config),'--api-port',str(port),str(root/'default/UN_RADIO.UZE')],cwd=d,stdout=log,stderr=log)
  api=CUzeBoxApi(port=port)
  try:
   api.wait_ready(20)
   rows=[]
   print('DEBUG',api.command('AUDIO_DEBUG ENABLE'),api.command('AUDIO_DEBUG BREAK OUTSIDE 127 129'),flush=True)
   for frames in [1,44]+[60]*105:
    api.command(f'RUN_FRAMES {frames}');state=api.wait_run_complete(15)
    def mem(n):
     a,size=symbols[n];return api.command(f'READ_MEM SRAM {a} {size}')['values']
    if state['frame']>=45:
     before=mem('sprites')[0]
     api.command('SET_INPUT 0 128 8');api.command('RUN_FRAMES 8');api.wait_run_complete(10)
     moved=mem('sprites')[0]
     assert moved>before, ('Cursor froze during connection/recovery',state['frame'],before,moved)
     api.command('SET_INPUT 0 64 8');api.command('RUN_FRAMES 8');api.wait_run_complete(10)
     assert mem('sprites')[0]<moved
    pcm=mem('mix_buf');scope=api.command('AUDIO_SCOPE SOURCE 4096')
    ram=int.from_bytes(bytes(api.command(f'READ_MEM SRAM {symbols["ur_radio_ram_bytes"][0]} 4')['values']),'little')
    text=bytes(api.command(f'READ_MEM SPIRAM {ram-3200} 80')['values']).split(b'\0')[0].decode('ascii','replace')
    debug=api.command('AUDIO_DEBUG STATUS')
    assert debug['hit']==0 and debug['peak_distance']==0,debug
    assert min(pcm)==max(pcm)==128
    row=dict(network_ui=mem('network_ui')[0],network_state=mem('network_state')[0],station_scroll=mem('station_scroll')[0],status=text,audio_writes=debug['event_total'],frame=state['frame'],pc=state.get('pc'),buffer_min=min(pcm),buffer_max=max(pcm),mix_pos=mem('mix_pos'),mix_bank=mem('mix_bank'),scope={k:v for k,v in scope.items() if k!='samples'})
    rows.append(row);print(json.dumps(row),flush=True)
   failure_at=next((i for i,r in enumerate(rows) if r['network_ui']==2),None)
   assert failure_at is not None, 'No error/retry state observed'
   assert any(r['network_ui']==1 for r in rows[failure_at+1:]), 'Connection did not automatically retry'
   assert {1,2}.issubset({r['network_ui'] for r in rows})
   # Park only the UI portion in NET_ERROR so the independent long-scroll/SD
   # checks below cannot be interrupted by the now-automatic reset/retry loop.
   api.command(f'WRITE_MEM SRAM {symbols["network_state"][0]} 10')
   api.command(f'WRITE_MEM SRAM {symbols["network_ui"][0]} 2')
   # Exercise the actual long-error line while parked in the error state.
   text=b'ESP8266 UZENET BOOTSTRAP NOT RESPONDING'
   api.command(f'WRITE_MEM SPIRAM {ram-3200} '+' '.join(map(str,text+b'\0')))
   api.command(f'WRITE_MEM SRAM {symbols["status_length"][0]} {len(text)}')
   api.command(f'WRITE_MEM SRAM {symbols["status_scroll"][0]} 0 8 0')
   api.command('RUN_FRAMES 96');api.wait_run_complete(10)
   assert mem('status_scroll')[0]>0, 'Long error did not advance'
   api.command('RUN_FRAMES 704');api.wait_run_complete(30)
   assert mem('status_scroll')[0]<6, 'Long error did not loop to its beginning'
   # Opening a missing SD utility must return to an interactive prompt.
   api.command('SET_INPUT 0 8 1');api.command('RUN_FRAMES 120');api.wait_run_complete(15)
   assert mem('network_ui')[0]==3, 'SD failure did not return to the main loop'
   before=mem('sprites')[0]
   api.command('SET_INPUT 0 128 8');api.command('RUN_FRAMES 8');api.wait_run_complete(10)
   assert mem('sprites')[0]>before, 'Cursor froze on the SD error prompt'
   api.command('SET_INPUT 0 1 1');api.command('RUN_FRAMES 5');api.wait_run_complete(10)
   assert mem('network_ui')[0]==1, 'B did not leave the SD error prompt'
   (out/'observations.json').write_text(json.dumps(rows,indent=2))
   result=api.command('AUDIO_DEBUG STATUS')
   (out/'audio-writes.json').write_text(json.dumps(result,indent=2))
   print('PASS: offline startup and recovery, every OCR2A write remains 0x80:',result['event_total'],flush=True)
   (out/'registers.json').write_text(json.dumps(api.command('READ_MEM IO 0 256'),indent=2))
  finally:
   try:api.command('QUIT')
   except Exception:pass
   api.close()
   try:proc.wait(timeout=5)
   except subprocess.TimeoutExpired:proc.kill();proc.wait()
