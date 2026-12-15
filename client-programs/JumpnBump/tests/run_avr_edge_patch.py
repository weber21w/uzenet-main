"""Whole-strip AVR packed-edge writes versus an independent pointer oracle."""
from pathlib import Path
import json,os,subprocess,tempfile,shutil
root=Path(__file__).resolve().parents[1];out=root/'tests/build/edge-patch';out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE']);stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',root/'tests/avr_edge_patch_test.c',root/'tests/avr_core_abi.S','-x','assembler-with-cpp',root/'videoModeRcProAm/m18_background.s','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
syms={a[2]:int(a[0],16)&4095 for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
native=(root/'tests/avr_core_runner.c').read_text().split('static unsigned read32')[0]
native+=''.join(f'#define S_{n.upper()} {syms[n]}\n' for n in ('phase','go','result','parameters','edge_guard'))
native+=r'''
static unsigned word(cu_state_cpu_t *c,unsigned a){return c->sram[a]|(c->sram[a+1]<<8);}
int main(int argc,char **argv){
 cu_state_cpu_t *c=cu_avr_get_state();memset(c->crom,255,sizeof c->crom);
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;fread(c->crom,1,sizeof c->crom,f);fclose(f);
 cu_avr_autofuse(FALSE);cu_avr_reset();unsigned cases=0;unsigned char expected[520];
 for(unsigned steps=0;steps<8000000;steps++){
  cu_avr_run();unsigned status=c->sram[S_RESULT];
  if(status){printf("{\"passed\":%s,\"cases\":%u,\"status\":%u}\n",status==165?"true":"false",cases,status);return status==165 && cases==116197?0:1;}
  unsigned phase=c->sram[S_PHASE];if(!phase)continue;
  if(phase==1){
   for(unsigned k=0;k<520;k++)expected[k]=(k*13+cases*7)^90;
   memcpy(c->sram+S_EDGE_GUARD,expected,sizeof expected);
   unsigned at=word(c,S_PARAMETERS)-S_EDGE_GUARD,p=word(c,S_PARAMETERS+2),q=word(c,S_PARAMETERS+4),flags=word(c,S_PARAMETERS+6);
   for(unsigned k=0;k<(flags&15);k++,at+=3,p+=8,q+=8){
    unsigned packed=expected[at]|(expected[at+1]<<8)|(expected[at+2]<<16);
    if(flags&16)packed=(packed&0xfff000)|(p>>3);
    if(flags&32)packed=(packed&0x000fff)|((q>>3)<<12);
    for(unsigned j=0;j<3;j++)expected[at+j]=packed>>(j*8);
   }
  }else if(phase==2){
   if(memcmp(expected,c->sram+S_EDGE_GUARD,sizeof expected)){
    fprintf(stderr,"edge pixel/guard mismatch in case %u\n",cases);return 1;
   }
   cases++;
  }else return 4;
  c->sram[S_PHASE]=0;c->sram[S_GO]=1;
 }
 fprintf(stderr,"edge-patch timeout after %u cases\n",cases);return 1;
}
'''
(out/'runner.c').write_text(native)
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-patch-core-') as temp:
    local=Path(temp)
    for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
    for n in names:shutil.copyfile(src/n,local/n)
    run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),out/'runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-patch-sd-') as sd:report=json.loads(run([runner,blob],cwd=sd))
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
