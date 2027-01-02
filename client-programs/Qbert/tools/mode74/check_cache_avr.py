#!/usr/bin/env python3
"""Time simulation+cache with native video live; the image is a held fixture."""
from pathlib import Path
import ctypes,hashlib,json,os,socket,statistics,struct,subprocess,sys,tempfile,time
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'verification/mode74-cache-avr';OUT.mkdir(exist_ok=True)
WORK=ROOT/'build/mode74';EMU=ROOT/'build/emulator-current';sys.path.insert(0,str(EMU/'tools'))
from cuzebox_api import CUzeboxEXApi
elf=ROOT/'mode74/Qbert-mode74-cache-bench.elf';rom=elf.with_suffix('.uze')
symbols={p[3]:(int(p[0])&65535,int(p[1])) for l in subprocess.check_output(['avr-nm','-S','--radix=d',str(elf)],text=True).splitlines() if len(p:=l.split())==4}
with tempfile.TemporaryDirectory() as d:
 binary=Path(d)/'rom.bin';subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(elf),str(binary)],check=True);flash=binary.read_bytes()
layout=struct.unpack_from('<2H',flash,symbols['native_cache_layout'][0])
code='''#include "COMPACT"
#include "RASTER"
u16 ReadJoypad(u8 p){(void)p;return 0;}
static const QbertTileState *Lookup(u8 x,u8 y){return TileStateAt(x,y);}
void Tile(u8 level,const u8 *states,s16 x,s16 y,u8 *out){
 QbertLevelDef d;ReadLevelDef(level,&d);qbert.heights=d.heights;qbert.layout_index=level;
 memcpy(qbert.tile_state,states,68);Mode74BoardTemplate(&qbert,Lookup,x,y,out);
}
'''.replace('COMPACT',str(ROOT/'mode74/CompactGame.c')).replace('RASTER',str(ROOT/'mode74/BoardRaster.c'))
(WORK/'cache-oracle.c').write_text(code)
subprocess.run(['gcc','-std=gnu99','-O2','-shared','-fPIC','-Wl,-Bsymbolic','-DQBERT_MAX_CREATURES=8','-DQBERT_MAX_DISCS=6','-DQBERT_MAX_PARTICLES=6','-DQBERT_MAX_STARS=4','-I'+str(ROOT/'tests/host'),str(WORK/'cache-oracle.c'),'-o',str(WORK/'cache-oracle.so')],check=True)
oracle=ctypes.CDLL(str(WORK/'cache-oracle.so'));oracle.Tile.argtypes=[ctypes.c_uint8,ctypes.c_void_p,ctypes.c_int16,ctypes.c_int16,ctypes.c_void_p]
config=OUT/'config.cfg';config.write_text('ResidentBootloader=0\nRenderPath=3\nEspAtFirmwareProfile="2"\nSpiRamPagesMode=3\nSerialRoute="1"\nEspEmulationModel="1"\nBaud="9600"\nUartProfile="1"\n')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
log=(OUT/'emulator.log').open('w');proc=subprocess.Popen([str(EMU/'cuzebox'),'--headless','--paused','--data-dir',str(OUT/'runtime'),'--config',str(config),'--api-port',str(port),str(rom)],env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
api=CUzeboxEXApi(port=port,timeout=30)
try:
 api.wait_ready(20);api.command('DIAGNOSTICS ENABLE');api.command('DIAGNOSTICS MASK 5');api.command('STACK_PROBE ON')
 def mem(address,n,region='SRAM'):
  out=[]
  for at in range(0,n,256):out+=api.command(f'READ_MEM {region} {address+at} {min(256,n-at)}')['values']
  assert len(out)==n;return bytes(out)
 def read(name):return mem(*symbols[name])
 def number(name):return int.from_bytes(read(name),'little')
 def marker(name):
  api.command(f'BREAK SET {symbols[name][0]//2}');api.command('RESUME');deadline=time.monotonic()+30
  while not api.get_state()['paused']:
   if time.monotonic()>deadline:raise AssertionError(('Marker timeout',name,api.get_state()))
   time.sleep(.005)
  regs=api.command('READ_REGS');api.command('BREAK CLEAR ALL');api.command('STEP_INTO');return regs['cycle']
 api.command('RUN_FRAMES 240');api.wait_run_complete(60);marker('NativeTestPresented')
 def verify():
  c=read('cache');assert len(c)==53,len(c);x,y=struct.unpack_from('<hh',c,37);ox,oy=c[41:43]
  assert not any(c[:37]),('Unfinished cache',list(c[:37]))
  game=symbols['qbert'][0];states=ctypes.create_string_buffer(mem(game+layout[0],68));level=mem(game+layout[1],1)[0]
  data=mem(0x4000,9248,'SPIRAM');out=ctypes.create_string_buffer(32)
  for ty in range(17):
   for tx in range(17):
    oracle.Tile(level,states,x+tx*8,y+ty*8,out);off=(((ty+oy)%17)*17+(tx+ox)%17)*32
    assert data[off:off+32]==out.raw,('AVR/SPI cache mismatch',tx,ty,x,y,level)
  return 9248
 compared=verify();cases=[]
 for mode,label,samples in [(0,'game camera',31),(1,'one-cell camera shifts',31),(2,'forced complete rebuild',5)]:
  api.command(f'WRITE_MEM SRAM {symbols["native_cache_sweep"][0]} {mode}')
  marker('NativeTestPresented');times=[];events=[];tiles=[]
  for i in range(samples):
   start=marker('NativeWorkStarted');end=marker('NativeTestPresented')
   times.append(((end-start)&0xffffffff)/28636.36);events.append(end);tiles.append(number('native_cache_rebuilt'))
   assert number('native_cache_error')==0
   assert list(read('native_late'))==[0,0,0],list(read('native_late'))
  compared+=verify();elapsed=((events[-1]-events[0])&0xffffffff)/28636360
  case=dict(workload=label,samples=samples,component_update_hz=(samples-1)/elapsed,median_work_ms=statistics.median(times),maximum_work_ms=max(times),minimum_tiles_rebuilt=min(tiles),maximum_tiles_rebuilt=max(tiles),median_tiles_rebuilt=statistics.median(tiles))
  cases.append(case);print(json.dumps(case),flush=True)
 stack=api.command('STACK_PROBE STATUS');end=int(next(l.split()[0] for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if l.endswith(' _end')),16)&65535
 assert stack['minimum_sp']>end+32,('Stack too close to BSS',hex(end),stack)
 diag=api.command('DIAGNOSTICS STATUS');assert diag['events']==0,diag
 result=dict(result='PASS',complete_game_port=False,foreground_rendering_benchmarked=False,uzenet_implemented=False,description='Two actual game ticks and an exact incremental background cache under the native 128x128/224-line video ISR; visible reference image held fixed. These are component rates, not full game FPS.',rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),cases=cases,actual_spi_cache_bytes_compared=compared,cache_state_bytes=symbols['cache'][1],ram_tiles_reserved=32,ordinary_sram_bytes=end-256,stack=stack,unused_bytes_between_bss_and_minimum_sp=stack['minimum_sp']-end,diagnostics=diag)
 (OUT/'results.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({k:v for k,v in result.items() if k!='cases'},indent=2))
finally:
 api.close();proc.terminate();proc.wait(timeout=10);log.close()
