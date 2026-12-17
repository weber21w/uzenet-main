#!/usr/bin/env python3
"""Measure native original-graphics work on AVR with the full HGR raster active."""
import argparse,ctypes as C,gzip,hashlib,json
from pathlib import Path
from emulator_session import Emulator,symbol
from raft_graphics_work_host import ROOT,raft_from_variables

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);args=ap.parse_args();folder=ROOT/'default/graphics-clock73';rom=folder/'GCLOCK73.UZE';elf=folder/'stage.elf';f=json.loads(gzip.decompress((ROOT/'tests/fixtures/raft_work_original.json.gz').read_bytes()))
 cases=[(f'{s["capture"]}:{tick}',s['entries'][tick-1]) for s in f['continuous'] for tick in (1,23,180)]
 cases += [(f'new-work:{i}',e) for i,e in sorted(enumerate(f['cases']),key=lambda v:v[1]['graphics_cycles'],reverse=True)[:6]]
 syms={n:symbol(elf,n) for n in ('probe_go','probe_status','probe_before','probe_after','probe_dpb','probe_result_dpb','probe_cycles','probe_start','probe_end','oregon_raft_graphics_clock_error')};results=[]
 with Emulator(args.emulator,rom) as emu:
  emu.wait(lambda:emu.read('SRAM',syms['probe_status'],1)==b'\1',step=1)
  screen=bytes((i*37+128)&255 for i in range(7680));emu.write('SPIRAM',0,screen+b'\0\0')
  for label,e in cases:
   before=raft_from_variables(e['before'],e['before_dpb']);after=raft_from_variables(e['after'],e['after_dpb'])
   if e.get('terminal_line',1170)!=1170:continue
   emu.write('SRAM',syms['probe_dpb'],bytes.fromhex(e['before_dpb']));emu.write('SRAM',syms['probe_before'],bytes(before));emu.write('SRAM',syms['probe_after'],bytes(after));emu.write('SRAM',syms['probe_go'],b'\1');emu.run(5)
   emu.wait(lambda:emu.read('SRAM',syms['probe_status'],1)==b'\2',step=5,frames=600)
   read=lambda name,count:int.from_bytes(emu.read('SRAM',syms[name],count),'little')
   cycles=read('probe_cycles',4);elapsed=(read('probe_end',2)-read('probe_start',2))&65535
   assert cycles==e['graphics_cycles'] and read('oregon_raft_graphics_clock_error',1)==0,(label,cycles,e['graphics_cycles'])
   assert emu.read('SRAM',syms['probe_result_dpb'],48).hex()==e['after_dpb'],(label,'DPB')
   assert emu.read('SPIRAM',0,7680)==screen,(label,'counter changed framebuffer')
   result=dict(case=label,source_graphics_cycles=cycles,original_body_fields=e['cycles_to_1170']/17030,native_graphics_compute_fields=elapsed,fits_body_budget=elapsed<e['cycles_to_1170']/17030);results.append(result);print(json.dumps(result),flush=True)
 report=dict(status='PASS',diagnostic_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),source_fixture_sha256=hashlib.sha256((ROOT/'tests/fixtures/raft_work_original.json.gz').read_bytes()).hexdigest(),all_fit_body_budget=all(r['fits_body_budget'] for r in results),cases=results,scope='Isolated native compiled DALLES cost counter; exact numeric graphics clocks/DPB and unchanged displayed framebuffer. BASIC work model and production scheduling are separate checks.')
 (ROOT/'tests/results/raft_graphics_work_avr.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));assert report['all_fit_body_budget']
if __name__=='__main__':main()
