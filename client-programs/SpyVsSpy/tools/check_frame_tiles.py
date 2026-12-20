#!/usr/bin/env python3
"""Compare native Mode13 tile output with original ROM pixels, then its beam."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import shutil
from check_fat import write_memory
from mainloop_oracle import WorkEmulator
from mux_native_inputs import corpus
from check_sparse import reference_line
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed
from title_assets import dac
from nes_colors import NES_REFERENCE_RGB
from tile_encoding import pair_tables


def main(a):
 height=a.height;suffix='' if height==224 else '-192'
 bands=[[8,232]] if height==224 else [[16,112],[120,216]]
 source_lines=[y for start,end in bands for y in range(start,end)]
 d=ROOT/('data/tests/frame-tiles'+suffix);obj=d/'obj';obj.mkdir(parents=True,exist_ok=True)
 from generate_frame_tiles import generate
 generate(height)
 sources=['src/live_fast_platform.S','src/mode13_video.S','data/frame-tiles'+suffix+'/render.S','src/frame_sprites.S','src/native_row_blit.S','src/frame_chr.S','src/frame_damage.S','src/frame_admission.S','src/frame_flags.S','src/frame_tile_pool.S','tests/mode13_fixture.S',str(Path(a.kernel).resolve()/'soundMixerNull.s'),str(Path(a.kernel).resolve()/'spiram.s')]
 flags=['-mmcu=atmega644','-DSPY_FRAME_HEIGHT='+str(height),'-Os','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL','-I..','-I../src','-I'+str(Path(a.kernel).resolve()),'-include','../src/mode13_video_config.h','-x','assembler-with-cpp','-MMD','-MP']
 objects=[]
 paths={str(Path(__file__).resolve()),str((ROOT/'data/mode13/raster.ld').resolve()),str((ROOT/'data/SpyVsSpy.dat').resolve()),str((ROOT/'mode13info.properties').resolve())}
 for n in ('rom-tiles.bin','rom-keys.bin','rom-masks.bin','bg-identities.bin','encode.bin','vertices.bin'):paths.add(str(ROOT/'data/mode13'/n))
 for n in ('tools/generate_frame_tiles.py','tools/generate_native_tiles.py','data/chr-4bpp.bin','data/native-tiles/key-groups.bin','data/native-tiles/key-values.bin','src/mode13_render.S','tools/check_sparse.py','tools/mux_native_inputs.py','tools/check_fat.py','tools/mainloop_oracle.py','tools/emulator.py','tools/rom.py','tools/nes_colors.py','tools/title_assets.py','data/stream/nes-dac.bin'):paths.add(str(ROOT/n))
 for i,p in enumerate(sources):
  path=Path(p);path=path if path.is_absolute() else ROOT/path;target=obj/f'{i}.o'
  subprocess.run([a.avr_prefix+'gcc',*flags,'-c',str(path),'-o',str(target)],cwd=ROOT/'default',check=True);objects.append(str(target))
  for name in target.with_suffix('.d').read_text().replace('\\\n',' ').split('\n\n',1)[0].split(':',1)[1].split():paths.add(str((ROOT/'default'/name).resolve()))
 elf=d/'mode13.elf';subprocess.run([a.avr_prefix+'gcc','-mmcu=atmega644','-Wl,--no-relax,--no-call-ret-replacement,--gc-sections,--undefined=__do_clear_bss,--section-start=.noinit=0x800100','-T'+str(ROOT/'data/mode13/raster.ld'),*objects,'-o',str(elf)],check=True)
 subprocess.run([a.avr_prefix+'objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
 subprocess.run([a.packrom,str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),'../mode13info.properties'],cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL)
 sy={p[2]:int(p[0],16) for l in subprocess.check_output([a.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=l.split())==3};addr=lambda n:sy[n]&65535
 frames,bindings,romhash=corpus(a.reference);frames=[f for f in frames if f['name'].startswith('captured-') and f['name']!='captured-title']
 if a.match:frames=[f for f in frames if a.match in f['name']]
 if a.limit:frames=frames[:a.limit]
 # Original gameplay captures plus targeted OAM changes. CHR/palettes remain
 # from the supplied ROM. No host admission lists or dirty-cell masks are used.
 base=next(f for f in frames if f['name']=='captured-after-start')
 if not a.limit and not a.match:
  cpu=bytearray(base['cpu']);cpu[0]&=~32
  cpu[0x200:0x300]=bytes([255,0,0,0])*64
  for i in range(9):cpu[0x200+4*i:0x204+4*i]=bytes([31,3+i,i%4,8+i*27])
  trial=dict(base,name='admission-nine',cpu=bytes(cpu),warm=False);frames.append(trial)
  for name,offset,value in [('early-y-exposes-ninth',0x200,32),('early-y-hides-admits-ninth',0x200,255),('right-edge-no-wrap',0x203,255),('flips-priority-palette',0x202,0xe3),('sprite-pattern-bank',0,cpu[0]^8),('sprite-height-16',0,cpu[0]^32),('background-left-clip',1,cpu[1]^2),('sprite-left-clip',1,cpu[1]^4),('sprite-disable',1,cpu[1]&~16),('grayscale',1,cpu[1]^1)]:
   c=bytearray(cpu);c[offset]=value;frames.append(dict(trial,name=name,cpu=bytes(c),warm=True))
  for delta in (1,2,7,8,15,31,63,127):
   c=bytearray(base['cpu'])
   for i in range(64):
    if c[0x200+4*i]<231:c[0x203+4*i]=(c[0x203+4*i]+delta)&255
   frames.append(dict(base,name=f'movement-{delta}',cpu=bytes(c),warm=True))
 if not a.limit and not a.match:
  empty_cpu=bytearray(base['cpu']);empty_cpu[0]&=~32
  empty_cpu[0x200:0x300]=bytes([255,0,0,0])*64
  empty=dict(base,name='empty-sprite-rows',cpu=bytes(empty_cpu),warm=False)
  frames.append(empty)
  added=bytearray(empty_cpu);added[0x200:0x204]=bytes([40,13,0,48])
  frames.append(dict(empty,name='admit-previously-empty-row',cpu=bytes(added),warm=True))
  moved=bytearray(added);moved[0x200]=64
  frames.append(dict(empty,name='move-between-admission-rows',cpu=bytes(moved),warm=True))
  frames.append(dict(empty,name='remove-final-sprite',warm=True))
 if not a.limit and not a.match:
  dense=next(f for f in frames if f['name']=='captured-after-a')
  frames.append(dict(dense,name='dense-seed',warm=False))
  for delta in (1,2,3,7,8,15,31,63,127):
   c=bytearray(dense['cpu'])
   for i in range(64):
    if c[0x200+i*4]<231:c[0x203+i*4]=(c[0x203+i*4]+delta)&255
   frames.append(dict(dense,name=f'dense-move-{delta}',cpu=bytes(c),warm=True))
 hashes={p:sha256(Path(p).read_bytes()).hexdigest() for p in sorted(paths)}
 tiles=chr_pixels(Rom.read(source_rom()).chr);results=[];rejected=[];pixel_count=0
 with WorkEmulator(a.emulator,elf.with_suffix('.uze'),d/'emulator') as emu:
  def stop(n):emu.command(f'RUN_TO {sy[n]//2}');emu.wait();return emu.command('READ_REGS')
  stop('m13_test_ready');emu.command('PROFILE CLEAR');emu.command('PROFILE ON');payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();write_memory(emu,'SPIRAM',0,payload)
  guard=bytes([0xa7])*60;write_memory(emu,'SRAM',0xf3c,guard)
  def invoke(f,cold=False):
   stop('m13_test_ready');write_memory(emu,'SPIRAM',0x15000,f['video'][:2084]+f['cpu'][0x200:0x300]);write_memory(emu,'SPIRAM',0x10200,f['cpu'][0x200:0x300])
   if cold:write_memory(emu,'SRAM',addr('spy_m13_bg_dirty'),b'\1')
   write_memory(emu,'SRAM',addr('m13_test_control'),bytes(f['cpu'][:2]));before=stop('spy_m13_render')
   probe={r:(r*73+19)&255 for r in (*range(2,18),28,29)}
   emu.commands(f'WRITE_REG R{r} {v}' for r,v in probe.items())
   old_native=emu.memory('SRAM',0x100,3228);old_ids={i for i in old_native[2304:2304+33*(height//8)] if i<64}
   tile_breaks={sy[n]//2 for n in ('spy_frame_direct_tile_ready','spy_frame_deferred_tile')}
   for pc in tile_breaks:emu.command(f"BREAK SET {pc}")
   while True:
    emu.command(f"RUN_TO {sy['m13_test_built']//2}");emu.wait();after=emu.command('READ_REGS')
    if (after['pc']&0x7fff)==sy['m13_test_built']//2:break
    if (after['pc']&0x7fff) not in tile_breaks:
     write_if_changed(d/'stop-failure.json',json.dumps(dict(name=f['name'],before=before,after=after,status=emu.command('RUN_STATUS'),stack=emu.command('STACK 80'),callstack=emu.command('CALLSTACK 24')),indent=2)+'\n')
    assert (after['pc']&0x7fff) in tile_breaks,('unexpected tile stop',f['name'],after['pc'],sy['m13_test_built']//2)
    live=emu.memory('SRAM',0x100,3228)
    assert all(live[i*32:i*32+32]==old_native[i*32:i*32+32] for i in old_ids),'direct blit touched a displayed tile'
    assert live[2048:2304+33*(height//8)]==old_native[2048:2304+33*(height//8)],'map/palette changed before publication'
    pc=after['pc']&0x7fff
    emu.command(f"BREAK CLEAR {pc}");emu.command('STEP_INTO');emu.wait();emu.command(f"BREAK SET {pc}")
   for pc in tile_breaks:emu.command(f"BREAK CLEAR {pc}")
   assert all(after['regs'][r]==v for r,v in probe.items()) and after['regs'][1]==0,'renderer ABI' 
   assert emu.memory('SRAM',0xf3c,60)==guard,'renderer touched source context'
   return emu.memory('SRAM',addr('m13_test_status'),1)[0],emu.command('READ_REGS')['cycle']-before['cycle']
  for f in frames:
   status,cycles=invoke(f,not f.get('warm',False))
   assert status==0,(f['name'],'status',status,'bg/total',emu.memory('SRAM',addr('spy_m13_bg_count'),2))
   native=emu.memory('SRAM',0x100,3228);lut=native[2048:2304];vram=native[2304:2304+33*(height//8)]
   prefix=emu.memory('SRAM',addr('spy_m13_bg_count'),1)[0]
   assert all(vram.count(i)<=1 for i in range(prefix,64)),('composite tile alias',f['name'])
   actual=bytearray()
   atlas=(ROOT/'data/mode13/rom-tiles.bin').read_bytes()
   for y in range(height):
    for x in range(256):
     index=vram[y//8*33+x//8];off=((y%8)*4+(x%8)//2)
     code=atlas[(index-64)*32+off] if index>=64 else native[index*32+off]
     actual.append(lut[code+(x&1)])
   ppu=bytearray(16384);ppu[0x2000:0x2800]=f['video'][:2048];ppu[0x2800:0x3000]=ppu[0x2000:0x2800];ppu[0x3f00:0x3f20]=f['video'][2048:2080]
   expected=b''.join(bytes(dac(NES_REFERENCE_RGB[c&(48 if f['cpu'][1]&1 else 63)]) for c in reference_line(tiles,f['cpu'],ppu,y)[3]) for y in source_lines)
   if actual!=expected:
    write_if_changed(d/'failure.json',json.dumps(dict(name=f['name'],differences=[(j,x,y) for j,(x,y) in enumerate(zip(actual,expected)) if x!=y][:100],vram=list(vram),lut=list(lut)),indent=2)+'\n')
    raise AssertionError((f['name'],'pixels',[(j,x,y) for j,(x,y) in enumerate(zip(actual,expected)) if x!=y][:12]))
   pixel_count+=len(actual)
   stage=emu.memory('SPIRAM',0x16000,0x37e0);status,replay=invoke(f)
   assert status==0 and emu.memory('SRAM',0x100,3228)==native,'repeat changed native picture'
   assert emu.memory('SPIRAM',0x16000,0x37e0)==stage,'repeat wrote staging/history'
   pixel_count+=len(actual)
   row=dict(name=f['name'],cycles=cycles,replay_cycles=replay,replay_unchanged=True,bg_slots=emu.memory('SRAM',addr('spy_m13_bg_count'),1)[0],total_slots=emu.memory('SRAM',addr('spy_m13_count'),1)[0],pixels=256*height);results.append(row);print('PASS:',row,flush=True)
  # Unsupported source emphasis and incompatible canonical palette aliases
  # must be explicit failures before publication, never silent color changes.
  for name,frame,status_expected in [('emphasis',dict(f,cpu=bytes([f['cpu'][0],f['cpu'][1]|32])+f['cpu'][2:]),1)]:
   status,_=invoke(frame);assert status==status_expected,(name,status)
   assert emu.memory('SRAM',0x100,3228)==native,'rejected image published'
   rejected.append(dict(name=name,status=status))
  video=bytearray(f['video']);video[2054]=video[2050]^1
  status,_=invoke(dict(f,video=bytes(video)));assert status==3,('palette alias rejection',status)
  assert emu.memory('SRAM',0x100,3228)==native,'unsupported palette published'
  rejected.append(dict(name='incompatible-palette-alias',status=status))
  # Restore the accepted source state after rejection before enabling scanout.
  status,_=invoke(f,True);assert status==0
  transitions=sorted({('RAM' if a<64 else 'ROM')+'-'+('RAM' if b<64 else 'ROM') for y in range(height//8) for a,b in zip(vram[y*33:y*33+32],vram[y*33+1:y*33+33])})
  assert len(transitions)==4,transitions
  write_memory(emu,'SRAM',addr('m13_test_show'),b'\1');emu.command('VIDEO_BEAM ENABLE');stop('m13_test_visible')
  prior=None;beam_rows=[]
  for y in range(height):
   emu.command(f'RASTER_BREAK SET {y+17+(224-height)//2} 1800');emu.wait();beam=emu.command('VIDEO_BEAM READ 0 1820');pixels=bytes(beam['pixels'])
   expanded=bytes(v for v in expected[y*256:(y+1)*256] for _ in range(6))
   assert pixels[235:1771]==expanded,('beam pixels',y)
   assert pixels[1771:1800]==bytes(29),('beam guard',y)
   if prior is not None:assert beam['line_start_abs']-prior==1820,('line cadence',y,beam['line_start_abs']-prior)
   prior=beam['line_start_abs'];beam_rows.append(dict(y=y,x=235,line_start=prior))
  emu.command('RASTER_BREAK CLEAR');print('PASS: Mode13 beam',len(beam_rows)*256,'pixels',beam_rows[0],flush=True)
  assert emu.memory('SPIRAM',0,len(payload))==payload,'asset mutation'
  emu.command('PROFILE OFF');profile={n:emu.command(f'READ_PROFILE {sy[n]//2} 1')['samples'][0]['hits'] for n in ('spy_frame_direct_pixel','spy_frame_deferred_tile','spy_frame_spi_tile','spy_frame_stage_fallback')}
  assert profile['spy_frame_direct_pixel'] and profile['spy_frame_spi_tile'],profile
 for p,h in hashes.items():assert sha256(Path(p).read_bytes()).hexdigest()==h,('input changed',p)
 write_if_changed(d/'report.json',json.dumps(dict(passed=True,sources=hashes,bindings={str(p):h for p,h in bindings.items()},emulator_sha256=sha256(Path(a.emulator).read_bytes()).hexdigest(),compiler_sha256=sha256(Path(shutil.which(a.avr_prefix+'gcc')).read_bytes()).hexdigest(),pixels=pixel_count,rejected=rejected,mixed_tile_transitions=transitions,profile_hits=profile,displayed_tiles_preserved=True,renderer_abi_checked=True,source_context_unchanged=True,height=height,source_y_bands=bands,pixel_scale=[1,1],rom_sha256=romhash,elf_sha256=sha256(elf.read_bytes()).hexdigest(),results=results,beam_rows=beam_rows,beam_pixels=256*height,full_width=256,live_gameplay=False,real_time_qualified=False),indent=2)+'\n')

if __name__=='__main__':
 p=argparse.ArgumentParser()
 for n in ('emulator','kernel','packrom','reference'):p.add_argument('--'+n,required=True)
 p.add_argument('--height',type=int,choices=(224,192),default=224);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--match');p.add_argument('--limit',type=int);main(p.parse_args())
