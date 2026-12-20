#!/usr/bin/env python3
"""Continuous-source/immutable-raster integration; never qualify frame speed by hiding waits."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import shutil
import sys
from live_world_oracle import Oracle
from mainloop_oracle import WorkEmulator
from check_fat import write_memory
from audit_reference import picture
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed
from title_assets import dac
from nes_colors import NES_REFERENCE_RGB
from PIL import Image


def main(a):
 if a.py65_path:sys.path.insert(0,a.py65_path)
 from py65.devices.mpu6502 import MPU
 elf=ROOT/'default/SpyLiveNative.elf';uze=elf.with_suffix('.uze');d=ROOT/'data/tests/live-native'
 sy={p[2]:int(p[0],16) for l in subprocess.check_output([a.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=l.split())==3};addr=lambda n:sy[n]&65535
 # Bind compiler-discovered transitive headers as well as assembler incbins.
 paths={'tools/check_live_native.py','default/Makefile.live-native','tools/live_world_oracle.py','tools/check_timed_world.py','tools/check_phase_work.py','tools/generate_timed_mode13.py','tools/dense_mode13_codegen.py','tools/generate_mode13.py','tools/fix_native_vectors.py','mode13info.properties','data/native/live-native/vectors.json','data/native/timed-mode13/manifest.json','data/native/timed-native/manifest.json','tools/generate_native_routines.py','tools/generate_native_tiles.py','data/native-tiles/key-groups.bin','data/native-tiles/key-values.bin','data/mode13/raster.ld','data/mode13/rom-tiles.bin','data/mode13/rom-keys.bin','data/mode13/rom-masks.bin','data/mode13/bg-identities.bin','data/mode13/encode.bin','data/mode13/vertices.bin','data/stream/nes-dac.bin','data/nmi-outline.bin','data/SpyVsSpy.dat','data/tests/source-nmi/reference-live','data/reference-source-phase/reference','tools/audit_reference.py','tools/nes_colors.py','tools/title_assets.py'}
 for dep in (ROOT/'default/obj-live-native').glob('*.d'):
  for name in dep.read_text().replace('\\\n',' ').split('\n\n',1)[0].split(':',1)[1].split():
   path=(ROOT/'default'/name).resolve()
   try:key=str(path.relative_to(ROOT))
   except ValueError:key=str(path)
   paths.add(key)
 hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in sorted(paths)}
 images={str(p.relative_to(ROOT)):sha256(p.read_bytes()).hexdigest() for p in (elf,uze)}
 rom=Rom.read(source_rom());payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();frames=[];fields=[];presentations=[];states=[];last_field=None
 def crop(raw):return raw[8*256:232*256]
 with WorkEmulator(a.emulator,uze,d/'emulator',filename='SpyVsSpy.uze') as emu:
  def put_native(p,data):
   while data:
    k=min(len(data),4096-(p&4095));write_memory(emu,'SRAM',p&4095,data[:k]);p+=k;data=data[k:]
  def read_native(p,n):
   out=b''
   while n:
    k=min(n,4096-(p&4095));out+=emu.memory('SRAM',p&4095,k);p+=k;n-=k
   return out
  def stop(n):
   nonlocal last_field
   while True:
    emu.command(f'RUN_TO {sy[n]//2}');emu.wait();r=emu.command('READ_REGS')
    if r['pc']==sy['spy_live_failed']//2:raise AssertionError(('native failure',emu.memory('SRAM',addr('spy_live_status'),1),r))
    if r['pc']==sy[n]//2:return r
    if r['pc']==sy['spy_live_present']//2:
     presentations.append(dict(cycle=r['cycle'],field_index=len(fields)))
     emu.command(f"BREAK CLEAR {sy['spy_live_present']//2}");emu.command('STEP_INTO');emu.wait();emu.command(f"BREAK SET {sy['spy_live_present']//2}")
     continue
    assert r['pc']==sy['spy_video_13']//2,('unexpected stop',n,r)
    assert emu.memory('SRAM',addr('spy_m13_commit_active'),1)==b'\0',('publication crossed visible deadline',r)
    cs=emu.memory('IO',0x22,1)[0]&16
    front=0
    print('Field entry',r['cycle'],list(emu.memory('SRAM',addr('sync_phase'),3)),flush=True) if len(fields)<4 else None
    before=read_native(0xd9c,480)
    emu.command(f"BREAK CLEAR {sy['spy_video_13']//2}")
    emu.command(f"RUN_TO {sy['spy_m13_field_finished']//2}");emu.wait()
    assert before==read_native(0xd9c,480),'raster touched source context'
    assert (emu.memory('IO',0x22,1)[0]&16)==cs,'raster changed foreground chip selection'
    start=r['cycle']
    if last_field is not None and start-last_field!=476840:raise AssertionError(('field cadence',start-last_field,r,emu.command('READ_REGS'),list(emu.memory('SRAM',addr('sync_phase'),3))))
    last_field=start;fields.append(dict(cycle=start,spi_selected=(cs==0),duration=emu.command('READ_REGS')['cycle']-start))
    emu.command(f"BREAK SET {sy['spy_video_13']//2}")
    emu.command('STEP_INTO');emu.wait()
  def source_state():
   state=bytearray(emu.memory('SPIRAM',0x10000,2048))
   state[:256]=read_native(0xd9c,256);state[0x400:0x440]=read_native(0xe9c,64);state[0x7a0:0x7b0]=read_native(0xedc,16)
   return bytes(state)
  def decoded():
   native=emu.memory('SRAM',0x100,3228);lut=native[2048:2304];vram=native[2304:];atlas=(ROOT/'data/mode13/rom-tiles.bin').read_bytes();out=bytearray()
   for y in range(224):
    for x in range(256):
     index=vram[y//8*33+x//8];off=(y&7)*4+(x&7)//2
     code=atlas[(index-64)*32+off] if index>=64 else native[index*32+off]
     out.append(lut[code+(x&1)])
   return bytes(out)
  stop('main');emu.command('SD_RESET');emu.command(f"BREAK SET {sy['spy_live_failed']//2}");emu.command('VIDEO_BEAM ENABLE')
  end=addr('__bss_end');put_native(end,bytes([0xa7])*(0x10e0-end))
  flash=emu.memory('FLASH',0,65536)
  stop('spy_live_initialized');print('Native initialization complete',flush=True)
  emu.command('PROFILE CLEAR');emu.command('PROFILE ON');emu.command(f"BREAK SET {sy['spy_live_present']//2}")
  oracle=Oracle(MPU,rom);oracle.initialize()
  state=source_state();expected=bytes(oracle.bus[:2048]);assert state[:0x160]+state[0x200:]==expected[:0x160]+expected[0x200:],'initial state'
  for i in range(a.frames):
   oracle.next(0 if i<2 or i>=6 else 1,0 if i<2 or i>=6 else 2)
   r=stop('spy_live_published');state=source_state();ctx=emu.memory('SRAM',addr('spy_m13_context'),144);video=emu.memory('SPIRAM',0x15000,2340);wanted=bytes(oracle.bus[:2048])
   assert state[:0x160]+state[0x200:]==wanted[:0x160]+wanted[0x200:],('source RAM',i,[(hex(j),x,y) for j,(x,y) in enumerate(zip(state,wanted)) if x!=y and (j<0x160 or j>=0x200)][:10])
   assert video==oracle.picture(),('source video',i)
   assert ctx[:60]==oracle.bus.device(),('source devices',i)
   assert ctx[78:105]==oracle.phase.state,('source phase',i)
   assert int.from_bytes(ctx[60:64],'little')==oracle.cpu.processorCycles&0xffffffff,('source clock',i)
   regs=r['regs'];nz=regs[6];assert (regs[2],regs[3],regs[4],regs[5],nz==0,bool(nz&128))==(oracle.cpu.a,oracle.cpu.x,oracle.cpu.y,oracle.cpu.p&1,bool(oracle.cpu.p&2),bool(oracle.cpu.p&128)),('source registers',i)
   cpu=bytearray(65536);cpu[:2048]=state;cpu[0]=ctx[0];cpu[1]=video[2080];cpu[0x200:0x300]=video[2084:2340]
   ppu=bytearray(16384);ppu[0x2000:0x2800]=video[:2048];ppu[0x2800:0x3000]=ppu[0x2000:0x2800];ppu[0x3f00:0x3f20]=video[2048:2080]
   expected=crop(bytes(dac(NES_REFERENCE_RGB[c]) for c in picture(chr_pixels(rom.chr),cpu,ppu)[1]));actual=decoded()
   assert actual==expected,('published pixels',i,[(j,x,y) for j,(x,y) in enumerate(zip(actual,expected)) if x!=y][:12])
   assert emu.memory('SRAM',addr('render_lines_count'),1)==bytes([224]),'scanout disabled'
   row=dict(index=i,cycle=r['cycle'],source_clock=int.from_bytes(ctx[60:64],'little'),image_sha256=sha256(actual).hexdigest(),positions=list(state[0x1e:0x20]+state[0x3e:0x40]))
   assert len(presentations)==i+1,('presentation count',presentations)
   present=presentations[-1];row['render_wall_cycles']=r['cycle']-present['cycle']
   row['render_raster_cycles']=sum(f['duration'] for f in fields if present['cycle']<=f['cycle']<r['cycle'])
   row['render_foreground_upper_bound']=row['render_wall_cycles']-row['render_raster_cycles']
   if frames:
    previous=frames[-1]['cycle'];row['publication_cycles']=r['cycle']-previous
    row['source_wall_cycles']=present['cycle']-previous
    row['source_raster_cycles']=sum(f['duration'] for f in fields if previous<=f['cycle']<present['cycle'])
    row['source_foreground_upper_bound']=row['source_wall_cycles']-row['source_raster_cycles']
    row['source_cpu_cycles']=(row['source_clock']-frames[-1]['source_clock'])&0xffffffff
   states.append(state)
   frames.append(row);print('PASS: publication',i,row,flush=True)
   rgb=bytes(c for v in actual for c in ((v&7)*255//7,((v>>3)&7)*255//7,(v>>6)*255//3));Image.frombytes('RGB',(256,224),rgb).save(d/f'frame-{i:03d}.png')
   emu.command(f"BREAK SET {sy['spy_video_13']//2}")
   next_raw=0 if i+1<2 or i+1>=6 else 0x80
   emu.command(f'SET_INPUT 0 {next_raw} 1000000');emu.command(f'SET_INPUT 1 {0 if next_raw==0 else 0x40} 1000000')
   emu.command('STEP_INTO');emu.wait()
  emu.command('PROFILE OFF')
  profile={n:emu.command(f'READ_PROFILE {sy[n]//2} 1')['samples'][0]['hits'] for n in ('__wrap_spy_apu_advance','.Bcopy_active','.Bclear_active','spy_native_oam_taken','spy_native_ppu_taken')}
  assert all(profile.values()),('optimized paths unobserved',profile)
  counts=dict(foreground_instructions=oracle.foreground,handler_instructions=oracle.handler,nmi_events=oracle.events)
  oracle.close()
  if a.frames>=8:
   assert states[5][0x1e]>states[1][0x1e] and states[7][0x1e]==states[6][0x1e],'controller1 movement/release'
   assert states[5][0x3e]<states[1][0x3e] and states[7][0x3e]==states[6][0x3e],'controller2 movement/release'
  # Verify a full physical field in the production executable, after the last
  # publication. Breakpoints observe execution; they inject no source timing.
  emu.command(f"BREAK CLEAR {sy['spy_video_13']//2}");emu.command(f"BREAK CLEAR {sy['spy_live_present']//2}")
  emu.command(f"RUN_TO {sy['spy_video_13']//2}");emu.wait();assert decoded()==actual,'front changed before beam check'
  assert emu.memory('SRAM',addr('spy_m13_commit_active'),1)==b'\0','commit overlaps final field'
  beam_rows=[];prior=None
  for y in range(224):
   emu.command(f'RASTER_BREAK SET {y+17} 1800');emu.wait();beam=emu.command('VIDEO_BEAM READ 0 1820')
   expanded=bytes(v for x,v in enumerate(actual[y*256:(y+1)*256]) for _ in range(6))
   assert bytes(beam['pixels'][235:1771])==expanded,('integrated beam pixels',y)
   assert beam['pixels'][1771:1800]==[0]*29,('integrated beam cutoff',y)
   if prior is not None:assert beam['line_start_abs']-prior==1820,('integrated line timing',y)
   prior=beam['line_start_abs'];beam_rows.append(dict(row=y,line_start=prior,x=235))
  emu.command('RASTER_BREAK CLEAR')
  emu.command(f"RUN_TO {sy['spy_m13_field_finished']//2}");emu.wait()
  assert emu.memory('FLASH',0,65536)==flash,'runtime flash mutation' 
  assert emu.memory('SPIRAM',0,len(payload))==payload,'asset mutation'
  tail=read_native(end,0x10e0-end);guard=next((i for i,v in enumerate(tail) if v!=0xa7),len(tail));assert guard>=16,('stack guard',guard)
  print('PASS:',len(fields),'continuous fields;',guard,'stack guard bytes',flush=True)
 for p,h in {**hashes,**images}.items():assert sha256((ROOT/p).read_bytes()).hexdigest()==h,('input changed during proof',p)
 write_if_changed(d/'report.json',json.dumps(dict(passed=True,sources=hashes,elf_sha256=sha256(elf.read_bytes()).hexdigest(),uze_sha256=sha256(uze.read_bytes()).hexdigest(),emulator_sha256=sha256(Path(a.emulator).read_bytes()).hexdigest(),frames=frames,physical_fields=fields,pixels=57344*len(frames),beam_pixels=57344,beam_rows=beam_rows,continuous_source_comparison=counts,profile_hits=profile,compiler_sha256=sha256(Path(shutil.which(a.avr_prefix+'gcc')).read_bytes()).hexdigest(),stack_guard=guard,source_view=[0,8,256,232],continuous_scanout=True,full_speed=False,complete_gameplay=False,power_on_alignment_qualified=False,audio_output=False,rollback=False,hardware_qualified=False),indent=2)+'\n')

if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--emulator',required=True);p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-');p.add_argument('--frames',type=int,default=8);main(p.parse_args())
