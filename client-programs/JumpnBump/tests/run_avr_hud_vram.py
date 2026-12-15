"""Verify all two-digit score writes, pointer wrap, SPI guards and AVR ABI."""
from pathlib import Path
import json,os,subprocess,tempfile,shutil
root=Path(__file__).resolve().parents[1];out=root/'tests/build/hud-vram';out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE']);kernel=(root/'../../../uzebox-master/kernel').resolve()
stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
flags=['-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-DSPIRAM_RELAX_GUARD=1']
spi=out/'spiram.o';elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc',*flags,'-x','assembler-with-cpp','-c',kernel/'spiram.s','-o',spi])
run(['avr-gcc',*flags,'-Wl,--gc-sections,--relax',root/'tests/avr_hud_vram_test.c',root/'tests/avr_core_abi.S',root/'gameplay/jnb_hud_vram.S',spi,'-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
syms={a[2]:int(a[0],16)&4095 for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
native=(root/'tests/avr_core_runner.c').read_text().split('static unsigned read32')[0]+'\n#include "cu_spir.h"\n'
native+=''.join(f'#define S_{n.upper()} {syms[n]}\n' for n in ('phase','go','result','parameters'))
native+=r'''
static unsigned word(cu_state_cpu_t *c,unsigned a){return c->sram[a]|(c->sram[a+1]<<8);}
static unsigned flash(cu_state_cpu_t *c,unsigned a){return c->crom[a]|(c->crom[a+1]<<8);}
int main(int argc,char **argv){
 cu_state_cpu_t *c=cu_avr_get_state();memset(c->crom,255,sizeof c->crom);
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;fread(c->crom,1,sizeof c->crom,f);fclose(f);
 cu_spir_set_size(2);cu_avr_autofuse(FALSE);cu_avr_reset();unsigned cases=0;unsigned char expected[131072];
 for(unsigned steps=0;steps<8000000;steps++){
  cu_avr_run();unsigned status=c->sram[S_RESULT];
  if(status){printf("{\"passed\":%s,\"cases\":%u,\"status\":%u}\n",status==165?"true":"false",cases,status);return status==165 && cases==1201?0:1;}
  unsigned phase=c->sram[S_PHASE];if(!phase)continue;
  if(phase==1){
   memset(expected,(cases*13)^90,sizeof expected);memcpy(cu_spir_get_state()->ram,expected,sizeof expected);
   unsigned tens=word(c,S_PARAMETERS),ones=word(c,S_PARAMETERS+2),base=word(c,S_PARAMETERS+4),a=word(c,S_PARAMETERS+6);
   for(unsigned y=0;y<8;y++){
    unsigned p=(flash(c,tens+y*2)+base)&65535,q=(flash(c,ones+y*2)+base)&65535,at=a+y*88;
    expected[at]=p;expected[at+1]=p>>8;expected[at+2]=q;expected[at+3]=q>>8;
   }
   c->iors[0x4d]&=~64;
  }else if(phase==2){
   if(memcmp(expected,cu_spir_get_state()->ram,sizeof expected) || (c->iors[0x4d]&64) || !(c->iors[0x22]&16)){
    fprintf(stderr,"HUD SPI/guard/CS mismatch at case %u\n",cases);return 1;
   }
   cases++;
  }else return 4;
  c->sram[S_PHASE]=0;c->sram[S_GO]=1;
 }
 fprintf(stderr,"HUD timeout after %u cases\n",cases);return 1;
}
'''
(out/'runner.c').write_text(native)
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-hud-core-') as temp:
    local=Path(temp)
    for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
    for n in names:shutil.copyfile(src/n,local/n)
    run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),out/'runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-hud-sd-') as sd:report=json.loads(run([runner,blob],cwd=sd))
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
