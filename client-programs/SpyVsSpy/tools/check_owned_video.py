#!/usr/bin/env python3
"""Qualify independent160-pixel SPI scanout before live integration."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from check_fat import write_memory
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed
from generate_owned_raster import generate,W
from nes_colors import NES_REFERENCE_RGB
from title_assets import dac


def main(a):
 generate();d=ROOT/'data/tests/owned-video';obj=d/'obj';obj.mkdir(parents=True,exist_ok=True)
 sources=['src/live_fast_platform.S','src/live_owned_video.S','src/sparse_palette.S','tests/owned_video_fixture.S',str(Path(a.kernel).resolve()/'soundMixerNull.s'),str(Path(a.kernel).resolve()/'spiram.s')]
 flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DSPY_SPI_VIDEO=1','-DF_CPU=28636360UL','-I..','-I../src','-I'+str(Path(a.kernel).resolve()),'-include','../src/live_owned_video_config.h','-x','assembler-with-cpp']
 objects=[]
 for i,p in enumerate(sources):
  path=Path(p);path=path if path.is_absolute() else ROOT/path;target=obj/f'{i}.o'
  subprocess.run([a.avr_prefix+'gcc',*flags,'-c',str(path),'-o',str(target)],cwd=ROOT/'default',check=True);objects.append(str(target))
 elf=d/'owned-video.elf';subprocess.run([a.avr_prefix+'gcc','-mmcu=atmega644','-Wl,--no-relax,--no-call-ret-replacement,--gc-sections,--undefined=__do_clear_bss,--section-start=.noinit=0x800100','-T'+str(ROOT/'data/owned-raster.ld'),*objects,'-o',str(elf)],check=True)
 subprocess.run([a.avr_prefix+'objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
 subprocess.run([a.packrom,str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),'../livefastinfo.properties'],cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL)
 sy={p[2]:int(p[0],16) for l in subprocess.check_output([a.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=l.split())==3};addr=lambda n:sy[n]&65535
 encode=(ROOT/'data/sparse/pair-encode.bin').read_bytes();indices=(ROOT/'data/sparse/palette-indices.bin').read_bytes()
 palette=bytes([15,1,17,33,15,6,22,38,15,9,25,41,15,12,28,44,15,16,32,48,15,19,35,51,15,23,39,55,15,27,43,59])
 expected=[];raw=bytearray()
 for y in range(224):
  pages=[(y//8+i)%4 for i in range(10)];pixels=[(x+y*7)%16 for x in range(160)]
  raw+=bytes(9+p for p in pages)+bytes(encode[pixels[x]|pixels[x+1]<<4] for x in range(0,160,2))
  expected.append(bytes(dac(NES_REFERENCE_RGB[palette[indices[(pages[x//16]<<4)|pixels[x]]]]) for x in range(160)))
 with WorkEmulator(a.emulator,elf.with_suffix('.uze'),d/'emulator') as emu:
  def stop(n):emu.command(f'RUN_TO {sy[n]//2}');emu.wait()
  stop('sparse_video_ready');write_memory(emu,'SPIRAM',0x15800,palette);write_memory(emu,'SPIRAM',0x16000,raw);write_memory(emu,'SRAM',addr('spy_owned_first'),raw[:17])
  guard=bytes((i*73+7)&255 for i in range(2048));write_memory(emu,'SRAM',0x100,guard)
  stop('sparse_video_armed');emu.command('VIDEO_BEAM ENABLE');prior=None;rows=[]
  for y in range(224):
   emu.command(f'RASTER_BREAK SET {y+17} 1800');emu.wait();beam=emu.command('VIDEO_BEAM READ 0 1820');p=bytes(beam['pixels'])
   expanded=bytes(v for i,v in enumerate(expected[y]) for _ in range(W[i]))
   hits=[i for i in range(len(p)-len(expanded)+1) if p[i:i+len(expanded)]==expanded]
   if not hits:
    write_if_changed(d/'failure.json',json.dumps(dict(y=y,beam=beam,expected=list(expanded)),indent=2)+'\n')
    raise AssertionError(('beam',y,[(i,x) for i,x in enumerate(p) if x][:12],beam['line_start_abs']))
   assert hits[0]==575,('beam position',y,hits[0])
   if prior is not None:assert beam['line_start_abs']-prior==1820,('line cadence',y,beam['line_start_abs']-prior)
   prior=beam['line_start_abs'];rows.append(dict(y=y,start=hits[0],line_start=prior))
  emu.command('RASTER_BREAK CLEAR');stop('spy_owned_field_finished')
  assert emu.memory('SRAM',0x100,2048)==guard,'raster changed source RAM'
  assert emu.memory('SPIRAM',0x16000,len(raw))==raw,'raster wrote published SPI'
  assert len(set(r['start'] for r in rows))==1,'beam drift'
  print('PASS:',len(rows)*160,'pixels; start',rows[0]['start'],flush=True)
 paths=(*sources,'tools/check_owned_video.py','tools/generate_owned_raster.py','videoModeSpyOwned/scanout.S','src/live_owned_video_config.h','videoModeSpyOwned/videoMode.def.h','data/owned/scanline.inc','data/owned-raster.ld')
 inputs={str(p):sha256((Path(p) if Path(p).is_absolute() else ROOT/p).read_bytes()).hexdigest() for p in paths}
 write_if_changed(d/'report.json',json.dumps(dict(passed=True,sources=inputs,elf_sha256=sha256(elf.read_bytes()).hexdigest(),emulator_sha256=sha256(Path(a.emulator).read_bytes()).hexdigest(),pixels=35840,rows=rows,source_ram_unchanged=True,published_spi_unchanged=True,live_gameplay=False),indent=2)+'\n')

if __name__=='__main__':
 p=argparse.ArgumentParser()
 for n in ('emulator','kernel','packrom'):p.add_argument('--'+n,required=True)
 p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
