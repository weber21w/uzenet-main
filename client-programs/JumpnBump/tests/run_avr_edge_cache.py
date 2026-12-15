"""Boot transpose on real AVR/SPI, with complete 128-KiB memory guards."""
from pathlib import Path
import json,os,subprocess,tempfile,shutil
root=Path(__file__).resolve().parents[1];out=root/'tests/build/edge-cache';out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE']);kernel=(root/'../../../uzebox-master/kernel').resolve()
stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
flags=['-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-DSPIRAM_RELAX_GUARD=1']
spi=out/'spiram.o';elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc',*flags,'-x','assembler-with-cpp','-c',kernel/'spiram.s','-o',spi])
run(['avr-gcc',*flags,'-Wl,--gc-sections,--relax',root/'tests/avr_edge_cache_test.c',root/'tests/avr_core_abi.S',spi,'-x','assembler-with-cpp',root/'videoModeRcProAm/m18_background.s','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
syms={a[2]:int(a[0],16)&4095 for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
native=(root/'tests/avr_core_runner.c').read_text().split('static unsigned read32')[0]+'\n#include "cu_spir.h"\n'
native+=''.join(f'#define S_{n.upper()} {syms[n]}\n' for n in ('phase','go','result','edge_scratch'))
native+=r'''
int main(int argc,char **argv){
 cu_state_cpu_t *c=cu_avr_get_state();memset(c->crom,255,sizeof c->crom);
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;fread(c->crom,1,sizeof c->crom,f);fclose(f);
 cu_spir_set_size(2);cu_avr_autofuse(FALSE);cu_avr_reset();unsigned cases=0;
 unsigned char expected[131072],scratch[800];
 for(unsigned steps=0;steps<8000000;steps++){
  cu_avr_run();unsigned status=c->sram[S_RESULT];
  if(status){printf("{\"passed\":%s,\"cases\":%u,\"status\":%u}\n",status==165?"true":"false",cases,status);return status==165 && cases==9?0:1;}
  unsigned phase=c->sram[S_PHASE];if(!phase)continue;
  if(phase==1){
   memset(expected,(cases*13)^90,sizeof expected);memset(scratch,0xa5,sizeof scratch);
   for(unsigned y=0;y<256;y++)for(unsigned x=0;x<44;x++){
    unsigned p=((y*29+x*13+cases*17)&4095)*8,at=(y*44+x)*2;
    expected[at]=p;expected[at+1]=p>>8;
   }
   memcpy(cu_spir_get_state()->ram,expected,sizeof expected);
   for(unsigned x=0;x<15;x++)for(unsigned y=0;y<256;y++){
    unsigned a=(y*44+x)*2,p=(expected[a]|(expected[a+1]<<8))>>3,q=(expected[a+2]|(expected[a+3]<<8))>>3;
    unsigned packed=p|(q<<12),at=0xd200+x*768+y*3;
    for(unsigned k=0;k<3;k++){
     expected[at+k]=packed>>(8*k);
     if(x==14)scratch[16+y*3+k]=packed>>(8*k);
    }
   }
   memset(c->sram+S_EDGE_SCRATCH,0xa5,sizeof scratch);c->iors[0x4d]&=~64;
  }else if(phase==2){
   if(memcmp(expected,cu_spir_get_state()->ram,sizeof expected) || memcmp(scratch,c->sram+S_EDGE_SCRATCH,sizeof scratch) || (c->iors[0x4d]&64) || !(c->iors[0x22]&16)){
    fprintf(stderr,"edge-cache memory/SPI/guard/CS mismatch at case %u\n",cases);return 1;
   }
   cases++;
  }else return 4;
  c->sram[S_PHASE]=0;c->sram[S_GO]=1;
 }
 fprintf(stderr,"edge-cache timeout after %u cases\n",cases);return 1;
}
'''
(out/'runner.c').write_text(native)
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-edge-core-') as temp:
    local=Path(temp)
    for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
    for n in names:shutil.copyfile(src/n,local/n)
    run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),out/'runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-edge-sd-') as sd:report=json.loads(run([runner,blob],cwd=sd))
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
