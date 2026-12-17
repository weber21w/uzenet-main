#!/usr/bin/env python3
"""Build an isolated AVR timing feasibility diagnostic; never alter the release."""
import argparse,hashlib,json,subprocess,zipfile
from pathlib import Path
from probe_raft_interpreter import cpu_parts,attach_jit
ROOT=Path(__file__).resolve().parents[1]
PRELUDE=r'''
#include <uzebox.h>
#include <spiram.h>
#include <avr/pgmspace.h>
#include "videoMode.h"
typedef u32 cycle_t;
#define UZESID_ENABLE_ILLEGAL_OPS 0
static u8 zp_ram[256],st_ram[128],cache_data[16][32];
static u16 cache_tag[16],cache_valid,cache_dirty;
static u8 cache_victim,cache_last=255;
static u8 ram_read,ram_write,prewrite,bank1=1,initial_sp;
volatile u8 probe_go,probe_status,probe_key,probe_initial[3];
volatile u16 probe_started,probe_finished,probe_misses;
volatile u32 ProbeCycles;volatile u16 ProbePC;
static const u8 source_rom[12288] PROGMEM={ROM_BYTES};
static void flush_slot(u8 slot){
 u16 bit=(u16)1u<<slot;
 if(cache_dirty&bit){WaitHsyncSafe(776);SpiRamWriteFrom(1,cache_tag[slot]<<5,cache_data[slot],32);cache_dirty&=(u16)~bit;}
}
static u8 *cached(u16 address,u8 write){
 u16 block=address>>5;u8 slot=cache_last;
 if(slot==255 || cache_tag[slot]!=block){
  slot=(u8)block&7u;u16 bit=(u16)1u<<slot;
  if(!(cache_valid&bit) || cache_tag[slot]!=block){
   u8 other=slot+8u;u16 other_bit=(u16)1u<<other;
   if((cache_valid&other_bit) && cache_tag[other]==block)slot=other;
   else{
    if(cache_valid&bit){if(!(cache_valid&other_bit))slot=other;else{if(cache_victim&(1u<<slot))slot=other;cache_victim^=(u8)(1u<<((u8)block&7u));}}
    flush_slot(slot);WaitHsyncSafe(776);SpiRamReadInto(1,block<<5,cache_data[slot],32);probe_misses++;
    cache_tag[slot]=block;cache_valid|=(u16)1u<<slot;
   }
  }
  cache_last=slot;
 }
 if(write)cache_dirty|=(u16)1u<<slot;
 return &cache_data[slot][address&31u];
}
static inline u8 opcode_read(u16 address){
 if(address>=0xd000u)return pgm_read_byte(source_rom+(address-0xd000u));
 if(address<256u)return zp_ram[(u8)address];
 return *cached(address,0);
}
static u8 CPUPeekByte(u16 address){
 if(address<256)return zp_ram[(u8)address];
 if(address>=384 && address<512)return st_ram[(u8)address-128u];
 if(address>=0x4000 && address<0x6000)return 0;
 if(address==0xc000)return probe_key;
 if(address==0xc010){probe_key&=127u;return probe_key;}
 if(address>=0xc080 && address<0xc090){
  bank1=!!(address&8);ram_read=(address&3)==0 || (address&3)==3;
  if(address&1){if(prewrite)ram_write=1;prewrite=1;}else{prewrite=ram_write=0;}return 0;
 }
 if(address>=0xd000 && !ram_read)return pgm_read_byte(source_rom+(address-0xd000u));
 if(address>=0xd000 && address<0xe000 && !bank1)address-=0x1000;
 return *cached(address,0);
}
static void CPUPokeByte(u16 address,u8 value){
 if(address<256){zp_ram[(u8)address]=value;return;}
 if(address>=384 && address<512){st_ram[(u8)address-128u]=value;return;}
 if(address>=0x4000 && address<0x6000)return;
 if(address>=0xd000){if(!ram_write)return;if(address<0xe000 && !bank1)address-=0x1000;}
 else if(address>=0xc000)return;
 *cached(address,1)=value;
}
static inline u8 cpu_mem_read(u16 address,cycle_t now){(void)now;return CPUPeekByte(address);}
static inline void cpu_mem_write(u16 address,u8 value,cycle_t now,u8 rmw){(void)now;(void)rmw;CPUPokeByte(address,value);}
'''
MAIN=r'''
static u16 field(void){u16 a,b;do{a=GetVsyncCounter();b=GetVsyncCounter();}while(a!=b);return a;}
int main(void){
 SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0);
 if(SpiRamInitGetSize()<2u){probe_status=255;for(;;)WaitVsync(1);}
 A2VideoUseHgr();A2HgrSetFramebuffer(0,0);A2HgrResumeRendering();
 probe_status=1;
 for(;;){
  while(!probe_go)WaitVsync(1);
  probe_go=0;probe_status=3;cache_valid=cache_dirty=0;cache_last=255;cache_victim=0;probe_misses=0;
  ram_read=ram_write=prewrite=0;bank1=1;initial_sp=zp_ram[0xf8];name_count=0;
  A2HgrResumeRendering();WaitVsync(2);probe_started=field();
  CPUExecute(0xd805,probe_initial[0],probe_initial[1],probe_initial[2],2000000UL);
  probe_finished=field();
  for(u8 i=0;i<16;i++)flush_slot(i);
  probe_status=2;
 }
}
'''
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--fast-lookup',action='store_true');ap.add_argument('--jit',action='store_true');ap.add_argument('--inline-math',action='store_true');ap.add_argument('--constant-lc',action='store_true');ap.add_argument('--instruction-cache',action='store_true');args=ap.parse_args()
 folder=ROOT/'default/vm-probe70';folder.mkdir(exist_ok=True)
 original=(ROOT.parent/'UzePOKEY/Pokey6502.c').read_text();prefix,body=cpu_parts(original)
 if args.inline_math:prefix=prefix.replace('static __attribute__((noinline)) void','static __attribute__((always_inline)) inline void')
 body=body.replace('cycle_t current_cycle = 0;','cycle_t current_cycle = 0;u8 instruction_cycles=0;')
 body=body.replace('#define next_cycle do { current_cycle++; } while(0)','#define next_cycle do { instruction_cycles++; } while(0)')
 body=body.replace('    read_byte(pc)\n#define read_idle_opcode','    opcode_read(pc)\n#define read_idle_opcode')
 body=body.replace('st_ram[sp--] = (byte);', 'if(sp>=128u)st_ram[sp-128u]=(byte);else CPUPokeByte(0x100u|sp,(byte));sp--;')
 body=body.replace('(sp == 0xff ? (quit = 1, 0) : st_ram[++sp])','(sp == 0xff ? (quit = 1, 0) : (++sp>=128u?st_ram[sp-128u]:CPUPeekByte(0x100u|sp)))')
 body=body.replace('while (!quit) {','''while (!quit) {
        current_cycle+=instruction_cycles;instruction_cycles=0;
        if(pc==0xd805 && zp_ram[0x75]==(1170&255) && zp_ram[0x76]==(1170>>8))break;
''')
 if args.fast_lookup:body=body.replace('        // Fetch opcode',(ROOT/'tools/raft_clock_fast_lookup.inc').read_text()+'\n        // Fetch opcode')
 if args.jit:body=attach_jit(body)
 at=body.rfind('}');body=body[:at]+'ProbeCycles=current_cycle+instruction_cycles;ProbePC=pc;\n'+body[at:]
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();assert hashlib.sha256(rom).hexdigest()=='aab38a03ca8deabbb2f868733148c2efd6f655a59cd9c5d058ef3e0b7aa86a1a'
 prelude=PRELUDE.replace('ROM_BYTES',','.join(str(b) for b in rom[0x1000:]))
 at=prelude.index('static inline u8 cpu_mem_read');prelude=prelude[:at]+(ROOT/'tools/raft_clock_names.inc').read_text()+prelude[at:]
 main_source=MAIN
 if args.instruction_cache:
  at=prelude.index('static inline u8 opcode_read')
  prelude=prelude[:at]+r'''
static u16 instruction_tags[8];static u8 instruction_bytes[8][16];
static __attribute__((noinline)) u8 instruction_miss(u16 address){
 u8 index=(u8)(address>>4)&7u;u16 base=address&0xfff0u;
 memcpy(instruction_bytes[index],cached(base,0),16);instruction_tags[index]=base;
 return instruction_bytes[index][address&15u];
}
static inline u8 instruction_read(u16 address){
 u8 index=(u8)(address>>4)&7u;
 if(instruction_tags[index]!=(address&0xfff0u))return instruction_miss(address);
 return instruction_bytes[index][address&15u];
}
''' +prelude[at:]
  prelude=prelude.replace('return *cached(address,0);\n}\nstatic u8 CPUPeekByte','return instruction_read(address);\n}\nstatic u8 CPUPeekByte',1)
  prelude=prelude.replace(' *cached(address,1)=value;', ' if(address<0xc000u){u8 index=(u8)(address>>4)&7u;if(instruction_tags[index]==(address&0xfff0u))instruction_tags[index]=65535u;}\n *cached(address,1)=value;')
  main_source=main_source.replace('ram_read=ram_write=prewrite=0;', 'for(u8 i=0;i<8;i++)instruction_tags[i]=65535u;ram_read=ram_write=prewrite=0;')
 if args.constant_lc:
  with zipfile.ZipFile(ROOT/'tests/build/tas-replay/raft-work-probe70/snapshots.zip') as z:card=z.read('raft_lc/0001_1070.bin')
  tables='static u8 lc_const_disabled;\nstatic const u8 source_art[1048] PROGMEM={'+','.join(str(b) for b in card[:0x418])+'};\nstatic const u8 source_shift[2048] PROGMEM={'+','.join(str(b) for b in card[0x670:0xe70])+'};\n'
  pos=prelude.index('static const u8 source_rom');prelude=prelude[:pos]+tables+prelude[pos:]
  prelude=prelude.replace(' if(address>=0xd000 && !ram_read)', ' if(address>=0xd000 && address<0xe000 && ram_read && bank1 && !lc_const_disabled){if(address<0xd418)return pgm_read_byte(source_art+(address-0xd000));if(address>=0xd670 && address<0xde70)return pgm_read_byte(source_shift+(address-0xd670));}\n if(address>=0xd000 && !ram_read)')
  prelude=prelude.replace('if(!ram_write)return;if(address<0xe000', 'if(!ram_write)return;if(bank1 && (address<0xd418 || (address>=0xd670 && address<0xde70)))lc_const_disabled=1;if(address<0xe000')
  main_source=main_source.replace('initial_sp=zp_ram[0xf8];','lc_const_disabled=0;initial_sp=zp_ram[0xf8];')
 (folder/'clock_probe.c').write_text(prelude+prefix+body+main_source)
 make=(ROOT/'default/Makefile.stage').read_text();make=make.replace('SOURCES += ../stage_diagnostic.c','SOURCES += vm-probe70/clock_probe.c');(folder/'Makefile').write_text(make)
 subprocess.run(['make','-C',str(ROOT/'default'),'-f','vm-probe70/Makefile','STAGE_KIND=diagnostic','STAGE_ID=0','STAGE_DIR=vm-probe70'],check=True)
 (folder/'gameinfo.properties').write_text('name=Oregon clock diagnostic\nauthor=Engineering probe\nyear=2026\nspiram=2\ndesc=Isolated timing feasibility experiment\n')
 subprocess.run([str(ROOT/'../../bin/packrom'),str(folder/'stage.hex'),str(folder/'CLOCK70.UZE'),str(folder/'gameinfo.properties')],check=True)
 manifest={'engineering_only':True,'options':vars(args),'diagnostic_sha256':hashlib.sha256((folder/'CLOCK70.UZE').read_bytes()).hexdigest(),'cpu_source_sha256':hashlib.sha256((ROOT.parent/'UzePOKEY/Pokey6502.c').read_bytes()).hexdigest(),'original_rom_sha256':hashlib.sha256(rom).hexdigest()}
 manifest['generated_source_sha256']=hashlib.sha256((folder/'clock_probe.c').read_bytes()).hexdigest()
 manifest['accelerator_sha256']={name:hashlib.sha256((ROOT/'tools'/name).read_bytes()).hexdigest() for name in ('raft_clock_fast_lookup.inc','raft_clock_names.inc')}
 (folder/'build_manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
 print('Isolated diagnostic only:',folder/'CLOCK70.UZE')
if __name__=='__main__':main()
