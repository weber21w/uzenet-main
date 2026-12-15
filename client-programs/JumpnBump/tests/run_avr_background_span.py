"""Real AVR/SPI batching: memory guards, row addressing, bank carry and ABI."""
from pathlib import Path
import json,os,subprocess,tempfile,shutil
root=Path(__file__).resolve().parents[1];out=root/'tests/build/background-span';out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE']);kernel=(root/'../../../uzebox-master/kernel').resolve()
stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
flags=['-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-DSPIRAM_RELAX_GUARD=1']
spi=out/'spiram.o';elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc',*flags,'-x','assembler-with-cpp','-c',kernel/'spiram.s','-o',spi])
run(['avr-gcc',*flags,'-Wl,--gc-sections,--relax',root/'tests/avr_background_span_test.c',root/'tests/avr_core_abi.S',spi,'-x','assembler-with-cpp',root/'videoModeRcProAm/m18_background.s','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
syms={a[2]:int(a[0],16)&4095 for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
native=(root/'tests/avr_core_runner.c').read_text().split('static unsigned read32')[0]+'\n#include "cu_spir.h"\n'
native+=''.join(f'#define S_{n.upper()} {syms[n]}\n' for n in ('phase','go','result','parameters','span_tiles','span_pixels'))
native+=r'''
static unsigned word(cu_state_cpu_t *c,unsigned a){return c->sram[a]|(c->sram[a+1]<<8);}
int main(int argc,char **argv){
 cu_state_cpu_t *c=cu_avr_get_state();memset(c->crom,255,sizeof c->crom);
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;fread(c->crom,1,sizeof c->crom,f);fclose(f);
 cu_spir_set_size(2);cu_avr_autofuse(FALSE);cu_avr_reset();unsigned cases=0;
 unsigned char expected[2304],spi[131072];
 if(S_SPAN_TILES+2304>4096)return 3;
 for(unsigned steps=0;steps<8000000;steps++){
  cu_avr_run();unsigned status=c->sram[S_RESULT];
  if(status){printf("{\"passed\":%s,\"cases\":%u,\"status\":%u}\n",status==165?"true":"false",cases,status);return status==165 && cases==8929?0:1;}
  unsigned phase=c->sram[S_PHASE];if(!phase)continue;
  if(phase==1){
   for(unsigned k=0;k<2304;k++)expected[k]=(k*13+cases*7)^90;
   memcpy(c->sram+S_SPAN_TILES,expected,sizeof expected);memset(spi,0xa5,sizeof spi);
   unsigned a=word(c,S_PARAMETERS)|(word(c,S_PARAMETERS+2)<<16),rows=word(c,S_PARAMETERS+4);
   unsigned dest=(word(c,S_PARAMETERS+6)-S_SPAN_TILES)&4095,cols=word(c,S_PARAMETERS+8);
   for(unsigned y=0;y<rows;y++)for(unsigned x=0;x<cols;x++){
    unsigned p=S_SPAN_PIXELS+((y*7+x*11)%32)*8,at=(a+y*88+x*2)&131071;
    spi[at]=p;spi[(at+1)&131071]=p>>8;
    for(unsigned k=0;k<8;k++)expected[dest+x*64+y*8+k]=c->crom[p+k];
   }
   memcpy(cu_spir_get_state()->ram,spi,sizeof spi);c->iors[0x4d]&=~64;
  }else if(phase==2){
   if(memcmp(expected,c->sram+S_SPAN_TILES,sizeof expected) || memcmp(spi,cu_spir_get_state()->ram,sizeof spi) || (c->iors[0x4d]&64) || !(c->iors[0x22]&16)){
    fprintf(stderr,"span pixels/SPI/guard/CS mismatch at case %u\n",cases);return 1;
   }
   cases++;
  }else return 4;
  c->sram[S_PHASE]=0;c->sram[S_GO]=1;
 }
 fprintf(stderr,"background-span timeout after %u cases\n",cases);return 1;
}
'''
(out/'runner.c').write_text(native)
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-span-core-') as temp:
    local=Path(temp)
    for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
    for n in names:shutil.copyfile(src/n,local/n)
    run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),out/'runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-span-sd-') as sd:report=json.loads(run([runner,blob],cwd=sd))
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
