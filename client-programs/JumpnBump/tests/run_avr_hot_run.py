"""Real AVR hot-record/packed-edge construction against a native scalar oracle."""
from pathlib import Path
import json,os,subprocess,tempfile,shutil
root=Path(__file__).resolve().parents[1];out=root/'tests/build/hot-run';out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE']);stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',root/'tests/avr_hot_run_test.c',root/'tests/avr_hot_run_abi.S','-x','assembler-with-cpp',root/'videoModeRcProAm/m18_hot.s',root/'videoModeRcProAm/m18_background.s','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
syms={a[2]:int(a[0],16)&4095 for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
native=(root/'tests/avr_core_runner.c').read_text().split('static unsigned read32')[0]
native+=''.join(f'#define S_{n.upper()} {syms[n]}\n' for n in ('phase','go','result','parameters','rcproam_vm','rcproam_vm_hot_rows','rcproam_vm_row_stream','rcproam_vm_ram_tiles','m18_exact_edge_ptrs','m18_edge_patch_first','m18_edge_patch_end'))
native+=r'''
static unsigned rng=1;
static unsigned rnd(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void put16(unsigned char *p,unsigned v){p[0]=v;p[1]=v>>8;}
int main(int argc,char **argv){
 cu_state_cpu_t *c=cu_avr_get_state();memset(c->crom,255,sizeof c->crom);
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;fread(c->crom,1,sizeof c->crom,f);fclose(f);
 cu_avr_autofuse(FALSE);cu_avr_reset();unsigned cases=0,first=0,end=0;
 unsigned char vm[14],hot[264],stream[256],tiles[2304],edge[504],params[16];
 for(unsigned step=0;step<16000000;step++){
  cu_avr_run();unsigned status=c->sram[S_RESULT];
  if(status){printf("{\"passed\":%s,\"cases\":%u,\"status\":%u}\n",status==165?"true":"false",cases,status);return status==165 && cases==150001?0:1;}
  unsigned phase=c->sram[S_PHASE];if(!phase)continue;
  if(phase==1){
   unsigned run=cases%24,start=(cases*7)%249,y=cases<65536?cases:rnd()%65536,x=cases>=65536 && cases<131072?cases-65536:rnd()%65536;
   unsigned fine=(cases>>2)&7,py=(cases>>5)&7,rows=1+(cases>>8)%8,screen=cases%(169-rows);
   unsigned width=(unsigned[]){1,44,256,65535}[(cases>>3)&3],base=rnd();if(cases%5==0)base|=65535;
   if(cases>=131072)width=rnd()%65536;
   for(unsigned k=0;k<14;k++)vm[k]=rnd();for(unsigned k=0;k<264;k++)hot[k]=k*13+cases;
   for(unsigned k=0;k<256;k++)stream[k]=rnd();for(unsigned k=0;k<2304;k++)tiles[k]=rnd();
   for(unsigned k=0;k<504;k++)edge[k]=k*7+cases;
   memcpy(c->sram+S_RCPROAM_VM_HOT_ROWS,hot,264);memcpy(c->sram+S_M18_EXACT_EDGE_PTRS,edge,504);
   for(unsigned k=0;k<4;k++)vm[k]=base>>(8*k);put16(vm+4,width);
   unsigned gap=(unsigned[]){0,0,1,2,7,255}[cases%6],idx=rnd()%36,second=(unsigned[]){0,1,5,255}[(cases>>3)&3],next=rnd()%36;
   stream[start]=gap;stream[start+1]=idx;stream[start+2]=second;stream[start+3]=next;
   unsigned t0=gap==0,t0idx=idx,t1=0,pos=start+2;
   if(fine){if(t0){gap=second;idx=next;pos+=2;}else gap=(gap-1)&255;t1=gap==0;}
   unsigned sy=(y*8+py)&65535,offset=((sy*width+x+(fine?2:1))*2)&65535,address=base+offset;
   unsigned char *d=hot+run*11;d[0]=gap;put16(d+1,idx*64);put16(d+3,S_RCPROAM_VM_ROW_STREAM+pos);
   d[5]=address;d[6]=address>>8;d[7]=address>>16;d[8]=t0|(t1<<1)|(fine<<2)|(py<<5);d[9]=d[10]=0;
   first=(cases%3==0)?168:rnd()%169;end=(cases%3==0)?0:rnd()%169;
   c->sram[S_M18_EDGE_PATCH_FIRST]=first;c->sram[S_M18_EDGE_PATCH_END]=end;
   if(t0 || (fine && t1)){
    if(screen<first)first=screen;if(screen+rows>end)end=screen+rows;
    for(unsigned k=0;k<rows;k++){
     unsigned at=(screen+k)*3,packed=edge[at]|(edge[at+1]<<8)|(edge[at+2]<<16);
     unsigned a=(S_RCPROAM_VM_RAM_TILES+t0idx*64+(py+k)*8)>>3;
     unsigned b=(S_RCPROAM_VM_RAM_TILES+idx*64+(py+k)*8)>>3;
     if(t0)packed=(packed&0xfff000)|(a&4095);if(fine && t1)packed=(packed&4095)|((b&4095)<<12);
     for(unsigned j=0;j<3;j++)edge[at+j]=packed>>(8*j);
    }
   }
   unsigned values[]={run,start,y,x,fine,py,screen,rows};for(unsigned k=0;k<8;k++)put16(params+k*2,values[k]);
   memcpy(c->sram+S_RCPROAM_VM,vm,14);memcpy(c->sram+S_RCPROAM_VM_ROW_STREAM,stream,256);memcpy(c->sram+S_RCPROAM_VM_RAM_TILES,tiles,2304);
   memcpy(c->sram+S_PARAMETERS,params,16);
  }else if(phase==2){
   if(memcmp(vm,c->sram+S_RCPROAM_VM,14)||memcmp(stream,c->sram+S_RCPROAM_VM_ROW_STREAM,256)||memcmp(tiles,c->sram+S_RCPROAM_VM_RAM_TILES,2304)||memcmp(hot,c->sram+S_RCPROAM_VM_HOT_ROWS,264)||memcmp(edge,c->sram+S_M18_EXACT_EDGE_PTRS,504)||memcmp(params,c->sram+S_PARAMETERS,16)||c->sram[S_M18_EDGE_PATCH_FIRST]!=first||c->sram[S_M18_EDGE_PATCH_END]!=end){fprintf(stderr,"hot record/edge/input mismatch case %u\n",cases);return 1;}
   cases++;
  }else return 4;
  c->sram[S_PHASE]=0;c->sram[S_GO]=1;
 }
 fprintf(stderr,"hot-run timeout at %u cases\n",cases);return 1;
}
'''
(out/'runner.c').write_text(native)
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-hot-core-') as temp:
 local=Path(temp)
 for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
 for n in names:shutil.copyfile(src/n,local/n)
 run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),out/'runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-hot-sd-') as sd:report=json.loads(run([runner,blob],cwd=sd))
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
