#!/usr/bin/env python3
"""Two actual stock Mode 74 cartridges over local Uzenet Room/TLS/UART-v4."""
from pathlib import Path
import argparse,concurrent.futures,hashlib,json,os,shutil,struct,subprocess,sys,tempfile,time
ROOT=Path(__file__).resolve().parents[2];EMU=ROOT/'build/emulator-current';SOURCE=ROOT/'build/uzenet-current'
parser=argparse.ArgumentParser();parser.add_argument('--free-run',action='store_true');parser.add_argument('--fields',type=int,default=1200);parser.add_argument('--moving',action='store_true');parser.add_argument('--level',type=int,choices=range(1,10),default=1);parser.add_argument('--music-stress',action='store_true',help='Queue original four-channel music in presentation state; never edit gameplay state');args=parser.parse_args()
sys.path.insert(0,str(EMU/'tools'))
from cuzebox_api import CUzeboxEXApi
from uzenet_local import LocalNetwork
from test_uzenet_room import port
work=ROOT/'verification'/('mode74-network-'+str(time.time_ns()));net=LocalNetwork(SOURCE,work,players=2,baud=9600)
elf=ROOT/'mode74/game/Qbert-mode74.elf';rom=elf.parent/'QBERT.UZE'
cartridge=work/'cartridge';cartridge.mkdir(parents=True,exist_ok=True);shutil.copyfile(rom,cartridge/'QBERT.UZE');rom=cartridge/'QBERT.UZE'
symbols={p[3]:(int(p[0])&65535,int(p[1])) for l in subprocess.check_output(['avr-nm','-S','--radix=d',str(elf)],text=True).splitlines() if len(p:=l.split())==4}
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'rom.bin';subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(elf),str(p)],check=True);flash=p.read_bytes()
layout=struct.unpack_from('<10H',flash,symbols['qbert_hash_layout'][0]);apis=[];report={}
netlayout=struct.unpack_from('<10H',flash,symbols['stock_net_layout'][0])
def memory(api,name):return bytes(api.command(f'READ_MEM SRAM {symbols[name][0]} {symbols[name][1]}')['values'])
def state(api):
 b=memory(api,'qbert_net');return dict(entry=b[34],phase=b[42],mask=b[netlayout[1]],applied=b[netlayout[2]],error=b[netlayout[3]],ticks=int.from_bytes(b[netlayout[4]:netlayout[4]+4],'little'),hash=b[netlayout[5]:netlayout[5]+4].hex(),baud=memory(api,'stock_net_baud')[0],delay=b[netlayout[6]],produced=b[netlayout[7]],accepted=b[netlayout[8]],remote_until=b[netlayout[9]])
def pacing(api):return {n:int.from_bytes(memory(api,'stock_net_'+n),'little') for n in ['fields','starved','catchups']}
def wait_pause(api,timeout=20):
 deadline=time.monotonic()+timeout
 while not api.get_state()['paused']:
  if time.monotonic()>deadline:raise AssertionError('Breakpoint timeout')
  time.sleep(.01)
def snapshot(api):
 data=bytearray()
 for i in range(0,layout[0],256):data.extend(api.command(f'READ_MEM SRAM {symbols["qbert"][0]+i} {min(256,layout[0]-i)}')['values'])
 for offset,size in [(layout[1],layout[2]),(layout[3],layout[4])]:data[offset:offset+size]=bytes(size)
 return bytes(data)
try:
 net.start()
 for i,identity in enumerate(net.identities):
  folder=work/f'player-{i+1}';config=identity['config'];config.write_text(config.read_text().replace('ResidentBootloader=1','ResidentBootloader=0').replace('EspAtTranslinkEnabled="1"','EspAtTranslinkEnabled="0"')+f'EspAtUzenetLinkEnabled="1"\nEspAtUzenetLinkKind="1"\nEspAtUzenetLinkHost="localhost"\nEspAtUzenetLinkPort="{net.room_port}"\nEspAtUzenetLinkAuth="3"\nEspAtUzenetLinkPki="{i}"\nEspAtUzenetLinkCa="{i}"\n')
  apiport=port();net.launch([EMU/'cuzebox','--headless','--paused','--data-dir',folder/'runtime','--config',config,'--api-port',str(apiport),rom],cwd=folder,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy',CUZEBOX_UZENET_TRACE='1'),name=f'emulator-{i+1}')
  a=CUzeboxEXApi(port=apiport,timeout=30);apis.append(a);a.wait_ready(20)
  a.command('DIAGNOSTICS ENABLE');a.command('DIAGNOSTICS MASK 5');a.command('SCANLINE_PROFILE ENABLE');a.command('SERIAL_TRACE ON')
  a.command('SCREENSHOT_SETTINGS PRESET WIDTH256');a.command('SCREENSHOT_SETTINGS SET X_WIDTH 576');a.command('SCREENSHOT_SETTINGS SET Y_SCALE 2')
  a.command('RUN_FRAMES 60');a.wait_run_complete(60)
  for _ in range(20):
   if memory(a,'nes_audio_ready')[0]:break
   a.command('RUN_FRAMES 30');a.wait_run_complete(60)
  assert memory(a,'nes_audio_ready')==b'\1',('audio cache load',memory(a,'nes_audio_error'))
  # Different local display choices must still share exactly the same game.
  if i:
   a.command('SET_INPUT 0 128 2');a.command('RUN_FRAMES 4');a.wait_run_complete(60);a.command('CLEAR_INPUT 0')
   a.command('RUN_FRAMES 4');a.wait_run_complete(60)
  for _ in range(args.level-1):
   a.command('SET_INPUT 0 1 2');a.command('RUN_FRAMES 4');a.wait_run_complete(60);a.command('CLEAR_INPUT 0');a.command('RUN_FRAMES 4');a.wait_run_complete(60)
  a.command('SET_INPUT 0 32 8');a.command('RUN_FRAMES 12');a.wait_run_complete(60);a.command('CLEAR_INPUT 0')
  a.command('SET_INPUT 0 8 8');a.command('RUN_FRAMES 12');a.wait_run_complete(60);a.command('CLEAR_INPUT 0');a.command('RESUME')
 deadline=time.monotonic()+150;last=None
 while time.monotonic()<deadline:
  states=[state(a) for a in apis];key=[(s['entry'],s['phase'],s['mask'],s['error'],s['ticks']//64,s['baud']) for s in states]
  if key!=last:print('Progress:',states,flush=True);last=key
  assert not any(s['error'] or s['phase']==6 for s in states),states
  if min(s['ticks'] for s in states)>=380:break
  time.sleep(.1)
 else:raise AssertionError(('Uzenet progress timeout',states))
 def both(command):
  with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:list(pool.map(lambda a:a.command(command),apis))
 def samples():
  return [dict(cycle=a.command('READ_REGS')['cycle'],frames=int.from_bytes(memory(a,'stock_frames'),'little'),ticks=state(a)['ticks'],pacing=pacing(a),audio={n:int.from_bytes(memory(a,'nes_audio_'+n),'little') for n in ['fields','missed','dropped','requests']}) for a in apis]
 def paired_fields(count):
  def step(a):a.command('RUN_FRAMES 1');a.wait_run_complete(10)
  with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
   for f in range(count):
    list(pool.map(step,apis))
    if not f%300:print('Paired fields:',f,'/',count,flush=True)
 # Freeze both endpoints together for atomic counter reads. Leave the running
 # emulators undisturbed between samples: debugger API polling changes host
 # scheduling and can manufacture clock skew that real consoles do not have.
 both('PAUSE')
 if not args.free_run:paired_fields(120)
 if args.moving:
  for i,a in enumerate(apis):
   sequence=[128,32,64,16] if i==0 else [32,128,16,64]
   pairs=' '.join(f'{mask} 8 0 32' for _ in range(8) for mask in sequence)
   a.command('CLEAR_INPUT 0');a.command('QUEUE_INPUT 0 '+pairs)
 if args.music_stress:
  # AVR Voice is seven bytes; AudioState has six voices followed by its
  # 16-byte request queue and count. Only presentation state is changed.
  # This keeps the original four-channel track active throughout the sample,
  # beyond the normal round-intro jingle. Neither canonical game is edited.
  assert symbols['nes_audio'][1]==97
  for a in apis:
   a.command(f'WRITE_MEM SRAM {symbols["nes_audio"][0]+42} 0 57')
   a.command(f'WRITE_MEM SRAM {symbols["nes_audio"][0]+58} 2')
  paired_fields(4)
 for a in apis:a.command('AUDIO_CAPTURE START SOURCE 24')
 baseline=samples();started=time.monotonic()
 if args.free_run:
  both('RESUME');time.sleep(20);both('PAUSE')
 else:paired_fields(args.fields)
 wall_seconds=time.monotonic()-started;final=samples()
 audio_captures=[]
 for i,a in enumerate(apis):
  a.command('AUDIO_CAPTURE STOP');stats=a.command('AUDIO_CAPTURE STATS SOURCE')
  assert not stats['silent'] and not stats['rail_low'] and not stats['rail_high'],stats
  a.command('AUDIO_CAPTURE SAVE SOURCE '+str(work/f'audio-player-{i+1}.wav'));audio_captures.append(stats)
 performance=[]
 for i,a in enumerate(apis):
  elapsed=((final[i]['cycle']-baseline[i]['cycle'])&0xffffffff)/28636360
  counts={n:(v-baseline[i]['pacing'][n])&65535 for n,v in final[i]['pacing'].items()}
  performance.append(dict(display_fps=(final[i]['frames']-baseline[i]['frames'])/elapsed,simulation_hz=(final[i]['ticks']-baseline[i]['ticks'])/elapsed,pacing=counts,emulated_cpu_seconds=elapsed,host_wall_seconds=wall_seconds))
 print('Pacing:',performance,flush=True);both('RESUME')
 # Move independent remote controllers, then compare both canonical states at
 # the same granted tick, without writing any game/simulation state.
 apis[0].command('SET_INPUT 0 128 30');apis[1].command('SET_INPUT 0 32 30');time.sleep(.7)
 for a in apis:a.command('CLEAR_INPUT 0');a.command(f'BREAK SET {symbols["QbertNetAdvance"][0]//2}');a.command('RESUME')
 for a in apis:wait_pause(a)
 checkpoint=((max(state(a)['ticks'] for a in apis)+63)//64)*64
 for attempt in range(300):
  states=[state(a) for a in apis]
  if states[0]['ticks']==states[1]['ticks']==checkpoint:break
  i=0 if states[0]['ticks']<states[1]['ticks'] else 1;a=apis[i]
  a.command('BREAK CLEAR ALL');a.command('STEP_INTO');a.command(f'BREAK SET {symbols["QbertNetTickApplied"][0]//2}');a.command('RESUME');wait_pause(a)
 else:raise AssertionError(('Could not align ticks',states))
 assert snapshot(apis[0])==snapshot(apis[1]),('Canonical game state differs',states)
 canonical=snapshot(apis[0]);checksum=2166136261
 for offset,value in enumerate(canonical):
  if any(start<=offset<start+size for start,size in [(layout[1],layout[2]),(layout[3],layout[4])]):continue
  checksum=((checksum^value)*16777619)&0xffffffff
 assert all(int.from_bytes(bytes.fromhex(s['hash']),'little')==checksum for s in states),('AVR checksum differs from Python FNV-1a',states,checksum)
 timings=[]
 for i,a in enumerate(apis):
  a.command('SCREENSHOT '+str(work/f'player-{i+1}.png'))
  assert not memory(a,'stock_render_error')[0]
  assert not int.from_bytes(memory(a,'nes_fault_pc'),'little'),memory(a,'nes_fault_pc').hex()
  diag=a.command('DIAGNOSTICS STATUS');assert diag['events']==0,diag
  rows=a.command('SCANLINE_PROFILE ROWS 60 64')['rows'];assert all(r['valid'] and r['line_cycles']==1820 for r in rows)
  timings.append(dict(rows=len(rows),cycles=1820))
  assert memory(a,'nes_audio_ready')==b'\1' and memory(a,'nes_audio_error')==b'\0'
  assert int.from_bytes(memory(a,'nes_audio_dropped'),'little')==0
 views=[dict(preset=memory(a,'stock_view')[0],logical_rows=memory(a,'stock_view_height')[0],physical_lines=memory(a,'stock_physical_lines')[0]) for a in apis]
 assert [v['preset'] for v in views]==[1,2],views
 stable=all(p['pacing']['starved']==0 and p['pacing']['catchups']==0 and p['pacing']['fields']>=args.fields-1 and 59.9<p['simulation_hz']<60.2 and 59.9<p['display_fps']<60.2 for p in performance)
 report=dict(result='PASS',starting_nes_level=args.level,stable_60hz=stable,independent_movement_during_sample=args.moving,rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),actual_network_gameplay=True,stock_mode74=True,esp_graphics_used=False,uart_baud=115200,states=states,performance=performance,clock_test='independent host clocks' if args.free_run else 'paired NTSC fields',viewports=views,canonical_game_state_identical=True,canonical_bytes_compared=layout[0],checksum_matches_python_fnv1a=True,timings=timings,screenshots=['player-1.png','player-2.png'])
 report['audio']=[{n:(final[i]['audio'][n]-baseline[i]['audio'][n])&65535 for n in ['fields','missed','dropped','requests']} for i in range(2)]
 report['audio_stress_original_music_request']=57 if args.music_stress else None
 report['audio_captures']=audio_captures
 assert all(a['missed']==0 and a['dropped']==0 and a['fields']>=args.fields-1 for a in report['audio']),report['audio']
 assert args.free_run or stable,('Network pacing is not stable 60 Hz',performance)
 (ROOT/'verification/latest-mode74-network.txt').write_text(str(work)+'\n');print(json.dumps(report,indent=2))
except Exception as e:
 report.update(result='FAIL',error=repr(e),states=[state(a) for a in apis])
 for i,a in enumerate(apis):
  a.command('PAUSE');a.command('SCREENSHOT '+str(work/f'failure-{i+1}.png'))
  (work/f'trace-{i+1}.json').write_text(json.dumps(a.command('SERIAL_TRACE READ 0 8192')))
 print(json.dumps(report,indent=2),flush=True);raise
finally:
 (work/'results.json').write_text(json.dumps(report,indent=2)+'\n')
 for a in apis:a.close()
 net.stop()
