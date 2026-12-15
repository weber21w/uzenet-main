"""Real AVR + real SPI RAM: exact spring writes, untouched guards and ABI."""
from pathlib import Path
import json,os,re,shutil,subprocess,tempfile
root=Path(__file__).resolve().parents[1];out=root/'tests/build/spring-vram';out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE']);kernel=(root/'../../../uzebox-master/kernel').resolve()
stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
flags=['-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-DSPIRAM_RELAX_GUARD=1','-I'+str(root)]
elf=out/'test.elf';blob=out/'test.bin'
spi=out/'spiram.o'
run(['avr-gcc',*flags,'-x','assembler-with-cpp','-c',kernel/'spiram.s','-o',spi])
run(['avr-gcc',*flags,'-Wl,--gc-sections,--relax',root/'tests/avr_spring_vram_test.c',root/'tests/avr_core_abi.S',root/'gameplay/jnb_spring_vram.S',spi,'-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
syms={a[2]:int(a[0],16)&4095 for line in run(['avr-nm',elf]).splitlines() if len(a:=line.split())==3}
rows=[int(v,0) for v in re.search(r'jnb_audio_spring_rows\[\].*?=\{(.*?)\}',(root/'data/audio/layout.h').read_text()).group(1).split(',')]
prefix=(root/'tests/avr_core_runner.c').read_text().split('static unsigned read32')[0]
native=prefix+'\n#include "cu_spir.h"\n'+''.join(f'#define S_{n.upper()} {syms[n]}\n' for n in ('phase','go','result','clocks'))
native+='static unsigned short rows[]={'+','.join(map(str,rows))+'};\n'
native+=r'''
int main(int argc,char **argv){
 cu_state_cpu_t *cpu=cu_avr_get_state();memset(cpu->crom,255,sizeof cpu->crom);
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;fread(cpu->crom,1,sizeof cpu->crom,f);fclose(f);
 cu_spir_set_size(2);cu_avr_autofuse(FALSE);cu_avr_reset();
 unsigned last=0,cases=0;unsigned char expected[131072];
 for(unsigned step=0;step<100000;step++){
  cu_avr_run();unsigned phase=cpu->sram[S_PHASE],status=cpu->sram[S_RESULT];
  if(status){if(status!=165){fprintf(stderr,"AVR failure %u\n",status);return 1;}
   unsigned a=0,b=0;for(unsigned k=0;k<4;k++){a|=cpu->sram[S_CLOCKS+k]<<(8*k);b|=cpu->sram[S_CLOCKS+4+k]<<(8*k);}
   printf("{\"passed\":true,\"cases\":%u,\"asm_clocks\":%u,\"c_clocks\":%u}\n",cases,a,b);return a<=b?0:1;
  }
  if(phase && phase!=last){
   if(phase>1){
    unsigned i=phase-2,frame=i==36?0:(i%18)/3;
    unsigned bases[]={0,0x1234,0xfff8},base=i==36?0x1234:bases[i%3];
    for(unsigned y=0;y<16;y++)for(unsigned x=0;x<3;x++){
     unsigned p=(rows[frame*48+(y/8)*24+x*8+y%8]+base)&65535;
     unsigned at=19044+y*88+x*2;expected[at]=p;expected[at+1]=p>>8;
    }
    if(memcmp(expected,cu_spir_get_state()->ram,sizeof expected) || (cpu->iors[0x4d]&64) || !(cpu->iors[0x22]&16)){
     fprintf(stderr,"SPI RAM mismatch/collision/CS failure at case %u\n",i);return 1;
    }
    cases++;
   }
   memset(expected,(phase*19)^165,sizeof expected);memcpy(cu_spir_get_state()->ram,expected,sizeof expected);
   cpu->iors[0x4d]&=~64;cpu->sram[S_GO]=1;last=phase;
  }
 }
 fputs("AVR spring test timeout\n",stderr);return 1;
}
'''
(out/'runner.c').write_text(native)
sources=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c']
runner=out/'runner'
run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(src),out/'runner.c',*[src/n for n in sources],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-spring-sd-') as sd:
    report=json.loads(run([runner,blob],cwd=sd))
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
