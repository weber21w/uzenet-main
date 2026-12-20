#!/usr/bin/env python3
"""Native dirty tracking and retained SPI row production from original ROM inputs."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from check_fat import write_memory
from check_sparse_dirty import cases
from mux_native_inputs import corpus
from mainloop_oracle import WorkEmulator
from check_sparse import reference_line
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed
from title_assets import dac
from nes_colors import NES_REFERENCE_RGB
from generate_owned_raster import generate


def main(a):
 generate();d=ROOT/'data/tests/owned-render';obj=d/'obj';obj.mkdir(parents=True,exist_ok=True)
 sources=['src/live_fast_platform.S','src/live_owned_video.S','src/owned_spi.S','src/owned_background.S','src/owned_pairs.S','src/owned_line.S','src/owned_render.S','src/owned_palette.S','tests/owned_render_fixture.S',str(Path(a.kernel).resolve()/'soundMixerNull.s'),str(Path(a.kernel).resolve()/'spiram.s')]
 flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DSPY_SPI_VIDEO=1','-DF_CPU=28636360UL','-I..','-I../src','-I'+str(Path(a.kernel).resolve()),'-include','../src/live_owned_video_config.h','-x','assembler-with-cpp']
 objects=[]
 for i,p in enumerate(sources):
  path=Path(p);path=path if path.is_absolute() else ROOT/path;target=obj/f'{i}.o'
  subprocess.run([a.avr_prefix+'gcc',*flags,'-c',str(path),'-o',str(target)],cwd=ROOT/'default',check=True);objects.append(str(target))
 elf=d/'owned-render.elf';subprocess.run([a.avr_prefix+'gcc','-mmcu=atmega644','-Wl,--relax,--no-call-ret-replacement,--gc-sections,--undefined=__do_clear_bss,--section-start=.noinit=0x800100,--wrap=SpiRamReadU8,--wrap=SpiRamWriteU8,--wrap=SpiRamReadInto,--wrap=SpiRamWriteFrom','-T'+str(ROOT/'data/owned-raster.ld'),*objects,'-o',str(elf)],check=True)
 subprocess.run([a.avr_prefix+'objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
 subprocess.run([a.packrom,str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),'../liveownedinfo.properties'],cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL)
 sy={p[2]:int(p[0],16) for l in subprocess.check_output([a.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=l.split())==3};addr=lambda n:sy[n]&65535
 frames,bindings,romhash=corpus(a.reference);pairs=cases(frames)
 # Consecutive movement keeps the caches live; include all palette/color and
 # dense source-OAM inputs rather than accepting the old tile/color rejects.
 base=next(f for f in frames if f['name']=='captured-after-a')
 for delta in (1,2,3,7,8,15,16,31,32,63,64,127,128,191,223,239):
  cpu=bytearray(base['cpu'])
  for i in range(64):
   if cpu[0x200+i*4]<231:cpu[0x203+i*4]=(cpu[0x203+i*4]+delta)&255
  pairs.append((f'repeated-x-{delta}',base,dict(base,cpu=bytes(cpu))))
 # A temporary PPUCTRL selection must not hide writes to the retained NT.
 old=base;video=bytearray(base['video']);video[70]=(video[70]+17)&255
 pairs.append(('temporary-control-write',old,dict(old,video=bytes(video),write_control=old['cpu'][0]^1)))
 if a.limit:pairs=pairs[:a.limit]
 paths=(*sources,'tools/check_owned_render.py','tools/generate_owned_raster.py','tools/check_sparse_dirty.py','tools/check_sparse.py','tools/mux_native_inputs.py','src/owned_config.h','src/sparse_config.h','src/ppu_config.h','src/resident_state.h','src/source_abi.h','src/storage_config.h','videoModeSpyOwned/scanout.S','videoModeSpyOwned/videoMode.def.h','src/live_owned_video_config.h','data/owned/scanline.inc','data/owned/background-pairs-low.bin','data/owned/background-pairs-high.bin','data/sparse/pair-vertices.bin','data/sparse/palette-indices.bin','data/stream/nes-dac.bin','data/sparse/pair-encode.bin','data/owned-raster.ld')
 inputs={str(p):sha256((Path(p) if Path(p).is_absolute() else ROOT/p).read_bytes()).hexdigest() for p in paths}
 tiles=chr_pixels(Rom.read(source_rom()).chr);results=[];rejected=[];pixels=0
 with WorkEmulator(a.emulator,elf.with_suffix('.uze'),d/'emulator') as emu:
  def stop(n):emu.command(f'RUN_TO {sy[n]//2}');emu.wait()
  def invoke(f,check_dirty=False):
   stop('stream_ready');ctrl,mask=f['cpu'][:2];off=(ctrl&1)*1024
   raw=f['video'][off:off+1024]+f['video'][2048:2080]+f['cpu'][0x200:0x300]
   write_memory(emu,'SPIRAM',0xf800,raw);write_memory(emu,'SRAM',addr('stream_build_control'),bytes([ctrl,mask]));write_memory(emu,'SRAM',addr('stream_write_control'),bytes([f.get('write_control',ctrl)]))
   stop('spy_owned_render')
   if check_dirty and 'write_control' in f:assert emu.memory('SRAM',addr('spy_owned_bg_rows'),28)[1]==255,'temporary control hid a current-NT write'
   before=emu.command('READ_REGS');emu.command('PROFILE CLEAR');emu.command('PROFILE ON');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS');emu.command('PROFILE OFF')
   for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],('ABI',r)
   assert after['regs'][1]==0
   writes=sum(emu.command(f'READ_PROFILE {sy[n]//2} 1')['samples'][0]['hits'] for n in ('__wrap_SpiRamWriteFrom','__wrap_SpiRamWriteU8'))
   stop('owned_render_done');return after['regs'][24],after['cycle']-before['cycle'],writes
  def check(f,name):
   nonlocal pixels
   ppu=bytearray(16384);ppu[0x2000:0x2800]=f['video'][:2048];ppu[0x2800:0x3000]=ppu[0x2000:0x2800];ppu[0x3f00:0x3f20]=f['video'][2048:2080]
   expected=b''.join(bytes(dac(NES_REFERENCE_RGB[c&(48 if f['cpu'][1]&1 else 63)]) for c in reference_line(tiles,f['cpu'],ppu,y)[3][48:208]) for y in range(8,232))
   front=int.from_bytes(emu.memory('SRAM',addr('spy_owned_front'),2),'little')+0x10000;raw=emu.memory('SPIRAM',front,90*224);lut=emu.memory('SRAM',addr('spy_owned_lut'),1025);actual=bytearray()
   for y in range(224):
    row=raw[y*90:(y+1)*90]
    for x,c in enumerate(row[10:]):
     p=(row[x//8]-9)*256;assert p in (0,256,512,768),(name,y,x,row[:10])
     actual+=bytes((lut[p+c],lut[p+c+1]))
   assert actual==expected,(name,'pixels',[(j,x,y) for j,(x,y) in enumerate(zip(actual,expected)) if x!=y][:12]);pixels+=len(expected)
  stop('stream_ready');payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();write_memory(emu,'SPIRAM',0,payload);sequence=False
  for name,old,new in pairs:
   continuing=name.startswith('repeated-x-') and sequence
   if not continuing:
    write_memory(emu,'SRAM',addr('spy_owned_valid'),b'\0');status,cold,_=invoke(old)
    if status:
     assert old['cpu'][1]&0xe0 and status==1,(name,'unexpected cold rejection',status);rejected.append(dict(name=name,stage='old',status=status));continue
    check(old,name+'/old')
   else:cold=0
   status,cycles,writes=invoke(new,True)
   if status:
    assert new['cpu'][1]&0xe0 and status==1,(name,'unexpected rejection',status);rejected.append(dict(name=name,stage='new',status=status));continue
   check(new,name+'/new');status,replay,replay_writes=invoke(new);assert status==0;check(new,name+'/repeat');assert replay_writes==0,(name,'unchanged presentation wrote SPI',replay_writes)
   sequence|=name.startswith('repeated-x-');results.append(dict(name=name,cold_cycles=cold,update_cycles=cycles,update_writes=writes,replay_cycles=replay,replay_writes=replay_writes));print('PASS: owned rows',name,cycles,'clocks;',replay,'repeat',flush=True)
  assert emu.memory('SPIRAM',0,len(payload))==payload,'ROM-derived asset cache mutation'
 for p,h in inputs.items():assert sha256((Path(p) if Path(p).is_absolute() else ROOT/p).read_bytes()).hexdigest()==h,p
 write_if_changed(d/'report.json',json.dumps(dict(passed=True,sources=inputs,bindings={str(p):v for p,v in bindings.items()},rom_sha256=romhash,elf_sha256=sha256(elf.read_bytes()).hexdigest(),emulator_sha256=sha256(Path(a.emulator).read_bytes()).hexdigest(),results=results,rejected=rejected,pixels=pixels,dirty_masks_supplied=False,admission_supplied=False,source_view=[48,8,208,232],tile_capacity_limit=False,palette_reduction=False,frame_deadline_qualified=False),indent=2)+'\n')
 print('PASS:',len(results),'pairs;',len(rejected),'explicit emphasis rejections;',pixels,'pixels',flush=True)

if __name__=='__main__':
 p=argparse.ArgumentParser()
 for n in ('emulator','kernel','packrom','reference'):p.add_argument('--'+n,required=True)
 p.add_argument('--avr-prefix',default='avr-');p.add_argument('--limit',type=int);main(p.parse_args())
