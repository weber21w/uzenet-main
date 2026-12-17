#!/usr/bin/env python3
"""Engineering probe: run original FLOAT work in a cycle-counting local 6502.

This does not change the release or replace its provisional raft clock. The
optional CPU source comes from the sibling UzePOKEY demo; no new dependency is
needed to build or run OREGON85.UZE.
"""
import argparse,ctypes as C,csv,hashlib,json,re,subprocess,tempfile,zipfile
from pathlib import Path
from analyze_reference_tas import variables
ROOT=Path(__file__).resolve().parents[1]
PRELUDE=r'''
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef uint32_t cycle_t;typedef int8_t s8;typedef int16_t s16;
#define UZESID_ENABLE_ILLEGAL_OPS 0
static u8 memory[65536],lc[16384],zp_ram[256],st_ram[256];
static u8 ram_read,ram_write,prewrite,bank1,keyboard;
static u8 initial_sp;
u32 ProbeCycles;u16 ProbePC;u32 coverage[65536],cycle_hist[65536][16];
static u8 CPUPeekByte(u16 address){
 if(address<256)return zp_ram[address];
 if(address<512)return st_ram[address-256];
 if(address==0xc000)return keyboard;
 if(address==0xc010){keyboard&=127;return keyboard;}
 if(address>=0xc080 && address<0xc090){
  bank1=!!(address&8);ram_read=(address&3)==0 || (address&3)==3;
  if(address&1){if(prewrite)ram_write=1;prewrite=1;}
  else{prewrite=ram_write=0;}return 0;
 }
 if(address>=0xd000 && ram_read)return lc[address>=0xe000?address-0xc000:address-0xd000+(bank1?0:4096)];
 return memory[address];
}
static void CPUPokeByte(u16 address,u8 value){
 if(address<256){zp_ram[address]=value;return;}
 if(address<512){st_ram[address-256]=value;return;}
 if(address>=0xd000){if(ram_write)lc[address>=0xe000?address-0xc000:address-0xd000+(bank1?0:4096)]=value;return;}
 if(address<0xc000)memory[address]=value;
}
static u8 cpu_mem_read(u16 address,cycle_t now){(void)now;return CPUPeekByte(address);}
static void cpu_mem_write(u16 address,u8 value,cycle_t now,u8 rmw){(void)now;(void)rmw;CPUPokeByte(address,value);}
void ProbeLoad(const u8 *low,const u8 *rom,const u8 *card,u8 key,u8 sp){
 memcpy(memory,low,49152);memcpy(memory+49152,rom,16384);memcpy(zp_ram,low,256);memcpy(st_ram,low+256,256);memcpy(lc,card,16384);
 ram_read=ram_write=prewrite=0;bank1=1;keyboard=key;initial_sp=sp;ProbeCycles=ProbePC=0;
}
void ProbeSave(u8 *low){memcpy(low,memory,49152);memcpy(low,zp_ram,256);memcpy(low+256,st_ram,256);}
'''
def cpu_parts(original):
 prefix=original[original.index('#define CPUEMU_PFLAG_N'):original.index('// Atari SAP memory mapping')]
 body=original[original.index('void CPUExecute('):]
 body=body.replace('u8 sp = 0xff, pflags = 0;','u8 sp = initial_sp, pflags = 0;')
 body=body.replace('const cycle_t current_cycle = 0;','cycle_t current_cycle = 0;')
 body=body.replace('#define next_cycle do { } while(0)','#define next_cycle do { current_cycle++; } while(0)')
 # The supplied movie's Virtu machine uses65C02 JMP(indirect): six clocks
 # and no NMOS page-wrap bug. Its per-PC histogram isolates this difference.
 body=body.replace('read_byte(((ADR + 1) & 0xff) | (ADR & 0xff00))', 'read_byte((u16)(ADR + 1))')
 body=body.replace('jump(t | (read_byte((u16)(ADR + 1)) << 8)); next_cycle;', 'jump(t | (read_byte((u16)(ADR + 1)) << 8)); next_cycle; next_cycle;')
 body=body.replace('case 0x3e: {// ROL abs,X\n    read_adr_abs_x;\n    unsigned int t = read_byte(ADR); next_cycle;', 'case 0x3e: {// 65C02 ROL abs,X\n    unsigned int t; read_byte_abs_x(t);')
 body,count=re.subn(r'(case 0x7e:\s*\{[^\n]*\n)    read_adr_abs_x;\n    unsigned int t = read_byte\(ADR\); next_cycle;', r'\1    unsigned int t; read_byte_abs_x(t);',body);assert count==1
 return prefix,body

def attach_jit(body):
 stem=ROOT/'data/generated/raft/clock_probe_jit'
 dispatch=Path(str(stem)+'_dispatch.inc').read_text();blocks=Path(str(stem)+'_blocks.inc').read_text()
 body=body.replace('        // Fetch opcode',dispatch+'\n        // Fetch opcode')
 tail='        }\n    }\n}\n';assert body.endswith(tail)
 return body[:-len(tail)]+'        }\n        continue;\n'+blocks+'\n    }\n}\n'

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--cpu-source',type=Path,default=ROOT.parent/'UzePOKEY/Pokey6502.c');ap.add_argument('--capture',default='raft-clock-probe70');ap.add_argument('--limit',type=int,default=12);ap.add_argument('--elide-hgr',action='store_true');ap.add_argument('--fast-lookup',action='store_true');ap.add_argument('--jit',action='store_true');ap.add_argument('--name-cache',action='store_true');ap.add_argument('--assert-match',action='store_true');args=ap.parse_args()
 original=args.cpu_source.read_text();prefix,body=cpu_parts(original)
 body=body.replace('u8 quit = 0;', 'u8 quit = 0,have_previous=0;u16 previous_pc=0;u32 previous_cycle=0;')
 body=body.replace('while (!quit) {','''while (!quit) {
        if(have_previous && current_cycle-previous_cycle<16)cycle_hist[previous_pc][current_cycle-previous_cycle]++;
        ProbeCycles=current_cycle;ProbePC=pc;
        if(pc==0xd805 && zp_ram[0x75]==(1170&255) && zp_ram[0x76]==(1170>>8))break;
        coverage[pc]++;previous_pc=pc;previous_cycle=current_cycle;have_previous=1;
''')
 if args.fast_lookup:body=body.replace('        // Fetch opcode', (ROOT/'tools/raft_clock_fast_lookup.inc').read_text()+'\n        // Fetch opcode')
 if args.jit:body=attach_jit(body)
 capture=ROOT/'tests/build/tas-replay'/args.capture;manifest=json.loads((capture/'replay_manifest.json').read_text())
 for name in ('snapshots.zip','raft.tsv'):assert hashlib.sha256((capture/name).read_bytes()).hexdigest()==manifest['capture_files'][name]
 rows=list(csv.DictReader((capture/'raft.tsv').open(),delimiter='\t'));starts={int(r['tick']):r for r in rows if r['line']=='1070'};ends={int(r['tick']):r for r in rows if r['line']=='1170'}
 with tempfile.TemporaryDirectory() as d:
  prelude=PRELUDE
  if args.name_cache:
   at=prelude.index('static u8 cpu_mem_read');prelude=prelude[:at]+(ROOT/'tools/raft_clock_names.inc').read_text()+prelude[at:]
   prelude=prelude.replace('initial_sp=sp;ProbeCycles=ProbePC=0;', 'initial_sp=sp;name_count=0;ProbeCycles=ProbePC=0;')
  if args.elide_hgr:
   prelude=prelude.replace('if(address<256)return zp_ram[address];','if(address>=0x4000 && address<0x6000)return 0;\n if(address<256)return zp_ram[address];')
   prelude=prelude.replace('if(address<256){zp_ram[address]=value;return;}','if(address>=0x4000 && address<0x6000)return;\n if(address<256){zp_ram[address]=value;return;}')
  source=Path(d)/'cpu.c';source.write_text(prelude+prefix+body);so=Path(d)/'cpu.so'
  subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-shared','-fPIC',str(source),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));B=C.POINTER(C.c_uint8);lib.ProbeLoad.argtypes=[B,B,B,C.c_uint8,C.c_uint8];lib.ProbeSave.argtypes=[B];lib.CPUExecute.argtypes=[C.c_uint16,C.c_uint8,C.c_uint8,C.c_uint8,C.c_uint32]
  rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();rom=(C.c_uint8*len(rom)).from_buffer_copy(rom);out=(C.c_uint8*49152)();results=[]
  with zipfile.ZipFile(capture/'snapshots.zip') as z:
   for tick in sorted(starts.keys()&ends.keys())[:args.limit]:
    before=z.read(f'raft/{tick:04}_1070.bin');card=z.read(f'raft_lc/{tick:04}_1070.bin');after=z.read(f'raft/{tick:04}_1170.bin');expected=variables(after);row=starts[tick]
    key=int(expected['scalars']['KE'])
    hist=((C.c_uint32*16)*65536).in_dll(lib,'cycle_hist');C.memset(C.addressof(hist),0,C.sizeof(hist))
    lib.ProbeLoad((C.c_uint8*len(before)).from_buffer_copy(before),rom,(C.c_uint8*len(card)).from_buffer_copy(card),key,int(row['sp']))
    lib.CPUExecute(0xd805,int(row['a']),int(row['x']),int(row['y']),2000000);lib.ProbeSave(out)
    actual=variables(bytes(out));cycles=C.c_uint32.in_dll(lib,'ProbeCycles').value;pc=C.c_uint16.in_dll(lib,'ProbePC').value;wanted=int(ends[tick]['cycles'])-int(row['cycles'])
    if not args.fast_lookup and not args.jit and f'raft_cpu/{tick:04}.tsv' in z.namelist():
     original_hist={}
     import io
     for item in csv.DictReader(io.StringIO(z.read(f'raft_cpu/{tick:04}.tsv').decode()),delimiter='\t'):original_hist[int(item['pc'],16),int(item['cycles'])]=int(item['count'])
     visited=(C.c_uint32*65536).in_dll(lib,'coverage');native_hist={(pc,c):n for pc,count in enumerate(visited) if count for c,n in enumerate(hist[pc]) if n};different={k:(original_hist.get(k,0),native_hist.get(k,0)) for k in original_hist.keys()|native_hist.keys() if original_hist.get(k,0)!=native_hist.get(k,0)}
     if different:print('HISTOGRAM_DIFF',tick,{(hex(pc),c):v for (pc,c),v in sorted(different.items())},flush=True)
    hgr_match=all(out[0x4000+((y&7)<<10)+(((y>>3)&7)<<7)+(y>>6)*40+x]==after[0x4000+((y&7)<<10)+(((y>>3)&7)<<7)+(y>>6)*40+x] for y in range(192) for x in range(40))
    scalar_match=actual['scalars']==expected['scalars'];array_match={n:a['values'] for n,a in actual['arrays'].items()}=={n:a['values'] for n,a in expected['arrays'].items()}
    result={'tick':tick,'pc':hex(pc),'cycles':cycles,'original_cycles':wanted,'difference':cycles-wanted,'rng_match':actual['random_state']==expected['random_state'],'hgr_match':hgr_match,'scalars_match':scalar_match,'arrays_match':array_match,'tc':actual['scalars'].get('TC'),'hp':actual['scalars'].get('HP'),'key':actual['scalars'].get('KE'),'original_key':expected['scalars'].get('KE'),'direction':actual['scalars'].get('DI'),'original_direction':expected['scalars'].get('DI')};results.append(result);print(json.dumps(result),flush=True)
    if args.assert_match:assert pc==0xd805 and cycles==wanted and result['rng_match'] and scalar_match and array_match and (args.elide_hgr or hgr_match),result
  coverage=(C.c_uint32*65536).in_dll(lib,'coverage');print('Executed unique PCs',sum(bool(n) for n in coverage),'instructions',sum(coverage))
  report={'capture':args.capture,'cpu_source_sha256':hashlib.sha256(args.cpu_source.read_bytes()).hexdigest(),'elide_hgr':args.elide_hgr,'fast_lookup':args.fast_lookup,'aot':args.jit,'name_cache':args.name_cache,'results':results,'scope':'Experimental local interpreter probe, not production clock or evidence of real-time timing parity'}
  report['accelerator_sha256']={name:hashlib.sha256((ROOT/'tools'/name).read_bytes()).hexdigest() for name in ('raft_clock_fast_lookup.inc','raft_clock_names.inc')}
  suffix=('-elide' if args.elide_hgr else '')+('-lookup' if args.fast_lookup else '')+('-aot' if args.jit else '')+('-names' if args.name_cache else '')
  (ROOT/f'tests/results/raft_interpreter_{Path(args.capture).name}{suffix}.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
