"""Real AVR sparse allocator: stream gaps, exhaustion, guards and ABI."""
from pathlib import Path
import json,os,subprocess,tempfile,shutil
root=Path(__file__).resolve().parents[1];out=root/'tests/build/allocate';out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE']);stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',root/'tests/avr_allocate_test.c',root/'tests/avr_core_abi.S','-x','assembler-with-cpp',root/'videoModeRcProAm/m18_allocate.s','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
syms={a[2]:int(a[0],16)&4095 for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
native=(root/'tests/avr_core_runner.c').read_text().split('static unsigned read32')[0]
native+=''.join(f'#define S_{n.upper()} {syms[n]}\n' for n in ('phase','go','result','returned','parameters','alloc_columns','alloc_map','rcproam_vm_row_stream','rcproam_vm_ram_tile_used','m18_sprite_overflow'))
native+=r'''
static void put16(unsigned char *p,unsigned v){p[0]=v;p[1]=v>>8;}
int main(int argc,char **argv){
 cu_state_cpu_t *c=cu_avr_get_state();memset(c->crom,255,sizeof c->crom);
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;fread(c->crom,1,sizeof c->crom,f);fclose(f);
 cu_avr_autofuse(FALSE);cu_avr_reset();unsigned cases=0,used,flag,end;
 unsigned char stream[256],cols[14],map[33],params[8];
 for(unsigned steps=0;steps<8000000;steps++){
  cu_avr_run();unsigned status=c->sram[S_RESULT];
  if(status){printf("{\"passed\":%s,\"cases\":%u,\"status\":%u}\n",status==165?"true":"false",cases,status);return status==165 && cases==179089?0:1;}
  unsigned phase=c->sram[S_PHASE];if(!phase)continue;
  if(phase==1){
   unsigned n=(cases/41)%13,at=((cases/(41*13))%21)*11,pat=(cases/(41*13*21))%16;
   used=cases%41;flag=(cases&1)?128:0;
   if(cases==179088){n=12;used=30;at=220;}
   memset(cols,0xa5,sizeof cols);memset(map,0x5a,sizeof map);
   for(unsigned i=0;i<n;i++)cols[i+1]=(pat+i*(pat+1))%31;
   for(unsigned i=1;i<=n;i++)for(unsigned j=i+1;j<=n;j++)if(cols[i]>cols[j]){unsigned t=cols[i];cols[i]=cols[j];cols[j]=t;}
   put16(params,S_ALLOC_COLUMNS+1);put16(params+2,n);put16(params+4,S_ALLOC_MAP+1);put16(params+6,at);
   memcpy(c->sram+S_ALLOC_COLUMNS,cols,sizeof cols);memcpy(c->sram+S_ALLOC_MAP,map,sizeof map);
   memcpy(c->sram+S_PARAMETERS,params,sizeof params);
   c->sram[S_RCPROAM_VM_RAM_TILE_USED]=used;c->sram[S_M18_SPRITE_OVERFLOW]=flag;
   for(unsigned i=0;i<256;i++)stream[i]=c->sram[S_RCPROAM_VM_ROW_STREAM+i]=(i*17+cases*3)^0x69;
   unsigned previous=0,have=0;end=at;
   for(unsigned k=0;k<n;k++){
    unsigned col=cols[k+1];map[1+col]=255;
    if(used>=36){flag=1;continue;}
    map[1+col]=used;stream[end++]=have?col-previous-1:col;stream[end++]=used++;
    previous=col;have=1;
   }
   stream[end++]=255;stream[end++]=0;
  }else if(phase==2){
   if(memcmp(stream,c->sram+S_RCPROAM_VM_ROW_STREAM,sizeof stream) ||
      memcmp(cols,c->sram+S_ALLOC_COLUMNS,sizeof cols) || memcmp(map,c->sram+S_ALLOC_MAP,sizeof map) ||
      memcmp(params,c->sram+S_PARAMETERS,sizeof params) ||
      used!=c->sram[S_RCPROAM_VM_RAM_TILE_USED] || flag!=c->sram[S_M18_SPRITE_OVERFLOW] ||
      (cases!=179088 && end!=c->sram[S_RETURNED])){
    fprintf(stderr,"allocator stream/map/overflow/guard mismatch in case %u\n",cases);return 1;
   }
   cases++;
  }else return 4;
  c->sram[S_PHASE]=0;c->sram[S_GO]=1;
 }
 fprintf(stderr,"allocate timeout after %u cases\n",cases);return 1;
}
'''
(out/'runner.c').write_text(native)
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-allocate-core-') as temp:
    local=Path(temp)
    for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
    for n in names:shutil.copyfile(src/n,local/n)
    run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),out/'runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-allocate-sd-') as sd:report=json.loads(run([runner,blob],cwd=sd))
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
