#!/usr/bin/env python3
"""Benchmark the isolated original-interpreter clock on the AVR emulator."""
import argparse,csv,hashlib,json,zipfile
from pathlib import Path
from analyze_reference_tas import variables
from emulator_session import Emulator,symbol
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);ap.add_argument('--capture',default='raft-work-probe70');ap.add_argument('--ticks',default='1,23,180');args=ap.parse_args()
 folder=ROOT/'default/vm-probe70';elf=folder/'stage.elf';rom=folder/'CLOCK70.UZE';capture=ROOT/'tests/build/tas-replay'/args.capture
 rows=list(csv.DictReader((capture/'raft.tsv').open(),delimiter='\t'));starts={int(r['tick']):r for r in rows if r['line']=='1070'};ends={int(r['tick']):r for r in rows if r['line']=='1170'};reports=[]
 symbols={n:symbol(elf,n) for n in ('probe_go','probe_status','probe_initial','probe_key','probe_started','probe_finished','probe_misses','ProbeCycles','ProbePC','zp_ram','st_ram')}
 with zipfile.ZipFile(capture/'snapshots.zip') as z,Emulator(args.emulator,rom) as emu:
  emu.wait(lambda:emu.read('SRAM',symbols['probe_status'],1)==b'\1',step=1,frames=600)
  for tick in map(int,args.ticks.split(',')):
   before=z.read(f'raft/{tick:04}_1070.bin');card=z.read(f'raft_lc/{tick:04}_1070.bin');after=z.read(f'raft/{tick:04}_1170.bin');expected=variables(after);row=starts[tick]
   guest=bytearray(before)+card[4096:8192]+card[:4096]+card[8192:];assert len(guest)==65536
   emu.write('SPIRAM',65536,guest);emu.write('SRAM',symbols['zp_ram'],before[:256]);emu.write('SRAM',symbols['st_ram'],before[384:512])
   frame=bytes(before[0x4000+((y&7)<<10)+(((y>>3)&7)<<7)+(y>>6)*40+x] for y in range(192) for x in range(40));emu.write('SPIRAM',0,frame+bytes(2))
   emu.write('SRAM',symbols['probe_initial'],bytes(int(row[k]) for k in ('a','x','y')));emu.write('SRAM',symbols['probe_key'],bytes((int(expected['scalars']['KE']),)))
   emu.write('SRAM',symbols['probe_go'],b'\1');emu.run(20)
   emu.wait(lambda:emu.read('SRAM',symbols['probe_status'],1)==b'\2',step=10,frames=2000)
   read=lambda n,size:int.from_bytes(emu.read('SRAM',symbols[n],size),'little')
   cycles=read('ProbeCycles',4);wanted=int(ends[tick]['cycles'])-int(row['cycles']);elapsed=(read('probe_finished',2)-read('probe_started',2))&65535;pc=read('ProbePC',2)
   rng=emu.read('SRAM',symbols['zp_ram']+0xc9,5).hex();assert pc==0xd805 and cycles==wanted and rng==expected['random_state'],(tick,pc,cycles,wanted,rng,expected['random_state'])
   actual_raw=bytearray(before);base=before[0x6a]<<8
   actual_raw[base:0xc000]=emu.read('SPIRAM',65536+base,0xc000-base)
   actual_raw[:256]=emu.read('SRAM',symbols['zp_ram'],256);actual_raw[384:512]=emu.read('SRAM',symbols['st_ram'],128)
   actual=variables(actual_raw)
   assert actual['scalars']==expected['scalars'],(tick,'AVR scalar state differs')
   assert {n:a['values'] for n,a in actual['arrays'].items()}=={n:a['values'] for n,a in expected['arrays'].items()},(tick,'AVR array state differs')
   assert emu.read('SPIRAM',0,7680)==frame,'guest VM damaged the displayed framebuffer'
   report={'tick':tick,'guest_cycles':cycles,'original_fields':cycles/17030,'avr_compute_fields':elapsed,'fits_original_budget':elapsed<=cycles/17030,'cache_misses':read('probe_misses',2),'rng_match':True,'scalars_and_arrays_match':True};reports.append(report);print(json.dumps(report),flush=True)
 result={'diagnostic_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'build':json.loads((folder/'build_manifest.json').read_text()) if (folder/'build_manifest.json').exists() else None,'cases':reports,'scope':'Isolated AVR feasibility benchmark; does not modify or validate the production release clock'}
 (ROOT/'tests/results/raft_clock_avr_probe.json').write_text(json.dumps(result,indent=2)+'\n')
if __name__=='__main__':main()
