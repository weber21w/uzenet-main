"""Whole standard-sprite strip on real AVR versus a native pixel/foreground oracle."""
from pathlib import Path
import argparse,hashlib,json,subprocess,tempfile,shutil,sys
parser=argparse.ArgumentParser();parser.add_argument('--aligned',action='store_true');parser.add_argument('--byte-step',action='store_true');parser.add_argument('--source-byte-step',action='store_true');args=parser.parse_args()
root=Path(__file__).resolve().parents[1];out=root/('tests/build/material-rows'+('-aligned' if args.aligned else '')+('-byte' if args.byte_step else '')+('-source' if args.source_byte_step else ''));out.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(root/'tools'));import cuex_source
src=cuex_source.select();stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc',f'-DM18_BYTE_STEP_SOURCE_ROWS={int(args.source_byte_step)}',f'-DM18_ALIGNED_MATERIAL_PALETTES={int(args.aligned)}',f'-DM18_BYTE_STEP_RAM_ROWS={int(args.byte_step)}','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',root/'tests/avr_material_rows_test.c',root/'tests/avr_material_rows_abi.S','-x','assembler-with-cpp',root/'videoModeRcProAm/m18_material_rows.s',root/'videoModeRcProAm/m18_blit.s','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
syms={a[2]:int(a[0],16) for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
if args.byte_step:assert syms['rcproam_vm_ram_tiles']%8==0
if args.source_byte_step:assert syms['strip_pixels']%16==0
native=(root/'tests/avr_core_runner.c').read_text().split('static unsigned read32')[0]
native+=''.join(f'#define S_{n.upper()} {syms[n]&4095}\n' for n in ('phase','go','result','parameters','strip_sprite','strip_map','rcproam_vm_ram_tiles','rcproam_vm','fg_calls','fg_count'))
native+=''.join(f'#define F_{n.upper()} {syms[n]}\n' for n in ('strip_pixels','strip_masks','strip_palette','jnb_foreground_presence'))
native+=r'''
static const unsigned char vertical[492][3]={VERTICAL};
static const unsigned char horizontal[136][2]={HORIZONTAL};
static void put16(unsigned char *p,unsigned v){p[0]=v;p[1]=v>>8;}
int main(int argc,char **argv){
 cu_state_cpu_t *c=cu_avr_get_state();memset(c->crom,255,sizeof c->crom);
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;fread(c->crom,1,sizeof c->crom,f);fclose(f);
 cu_avr_autofuse(FALSE);cu_avr_reset();unsigned cases=0,expected_calls=0;
 unsigned char expected[2304],map[5],sprite[16],state[14],params[14],calls[48];
 for(unsigned steps=0;steps<16000000;steps++){
  cu_avr_run();unsigned status=c->sram[S_RESULT];
  if(status){printf("{\"passed\":%s,\"cases\":%u,\"status\":%u}\n",status==165?"true":"false",cases,status);return status==165 && cases==333185?0:1;}
  unsigned phase=c->sram[S_PHASE];if(!phase)continue;
  if(phase==1){
   unsigned sy,rows,py,sx,count,flags=cases&3;
   if(cases<65536){
    sy=(cases>>12)&15;rows=1;py=(cases>>6)&7;sx=(cases>>8)&15;count=16-sx;
   }else{
    unsigned g=cases-65536;if(g>=492*136*4)g=491*136*4+135*4+3;
    unsigned h=(g/4)%136,v=g/(4*136);sy=vertical[v][0];rows=vertical[v][1];py=vertical[v][2];
    sx=horizontal[h][0];count=horizontal[h][1];
   }
   unsigned line=cases%(169-rows),camera_x=(cases%5==0)?65530:(cases*17)%113,camera_y=(cases%11==0)?65530:(cases*7)%300;
   int x=sx?-(int)sx:(count<16?(int)(240-count):(int)(cases%225)),y=(int)line-(int)sy;
   memset(state,0,sizeof state);
   unsigned mode=(cases/7)%4;state[2]=mode==1||mode==2?1:mode==3?2:0;state[0]=mode==2;
   put16(state+8,camera_x);put16(state+10,camera_y);
   unsigned menu=mode==1;
   put16(sprite,x);put16(sprite+2,y);sprite[4]=sprite[5]=16;
   sprite[6]=(cases&16)?16:0;sprite[7]=(cases&32)?2:0;
   put16(sprite+8,F_STRIP_PIXELS);put16(sprite+10,F_STRIP_MASKS);put16(sprite+12,F_STRIP_PALETTE);
   sprite[14]=flags|((cases>>5)&252);sprite[15]=1;
   unsigned missing=(cases>>2)&7;
   map[0]=0xa5;map[1]=(missing&1)?255:3;map[2]=(missing&2)?255:17;map[3]=(missing&4)?255:32;map[4]=0x5a;
   unsigned px=(cases>>3)&7;
   put16(params,S_STRIP_SPRITE);put16(params+2,sy);put16(params+4,rows);put16(params+6,py*8+px);
   put16(params+8,sx);put16(params+10,S_STRIP_MAP+1);put16(params+12,count);
   for(unsigned k=0;k<2304;k++)expected[k]=(k*13+cases*7)^90;
   for(unsigned k=0;k<256;k++)c->crom[F_STRIP_PIXELS+k]=(k*7+(k/16)*3+(cases>>6))&15;
   for(unsigned k=0;k<16;k++)c->crom[F_STRIP_PALETTE+k]=(k*29+cases*3)^0x5a;
   for(unsigned r=0;r<16;r++){
    unsigned bits=cases<65536?cases:(cases*109+r*7919)^0xa55a;
    if(cases>=65536 && r%7==0)bits=0;
    if(cases>=65536 && r%7==1)bits=65535;
    c->crom[F_STRIP_MASKS+r*2]=bits>>8;c->crom[F_STRIP_MASKS+r*2+1]=bits;
   }
   expected_calls=0;memset(calls,0x77,sizeof calls);
   for(unsigned k=0;k<352;k++)c->crom[F_JNB_FOREGROUND_PRESENCE+k]=((k*7+cases)/8)%5==0;
   unsigned wx0=(camera_x+x+sx)&65535,wy0=(camera_y+y+sy)&65535;
   unsigned strip_present=wx0>=352 || wy0>=249 ||
       c->crom[F_JNB_FOREGROUND_PRESENCE+(wy0/8)*11+wx0/32] ||
       c->crom[F_JNB_FOREGROUND_PRESENCE+((wy0+rows-1)/8)*11+wx0/32];
   for(unsigned j=0;j<rows;j++){
    unsigned source_y=(flags&2)?15-sy-j:sy+j;
    unsigned raw=(c->crom[F_STRIP_MASKS+source_y*2]<<8)|c->crom[F_STRIP_MASKS+source_y*2+1];
    unsigned wx=(camera_x+x+sx)&65535,wy=(camera_y+y+sy+j)&65535;
    if(raw && !menu && strip_present){
     put16(calls+expected_calls*6,wx);put16(calls+expected_calls*6+2,wy);put16(calls+expected_calls*6+4,flags&1);expected_calls++;
    }
    for(unsigned k=0;k<count;k++){
     unsigned source_x=(flags&1)?15-sx-k:sx+k,tile=map[1+(px+k)/8];
     if(!(raw&(32768U>>source_x)) || tile==255)continue;
     if(!menu && wx<352 && wy<256 && c->crom[F_JNB_FOREGROUND_PRESENCE+(wy/8)*11+wx/32] && ((wx+k)*3+wy*5)%17<3)continue;
     expected[tile*64+(py+j)*8+(px+k)%8]=c->crom[F_STRIP_PALETTE+c->crom[F_STRIP_PIXELS+source_y*16+source_x]];
    }
   }
   /* Start from scenery; expected already contains the composed pixels. */
   for(unsigned k=0;k<2304;k++)c->sram[S_RCPROAM_VM_RAM_TILES+k]=(k*13+cases*7)^90;
   memcpy(c->sram+S_STRIP_SPRITE,sprite,16);memcpy(c->sram+S_STRIP_MAP,map,5);
   memcpy(c->sram+S_RCPROAM_VM,state,14);memcpy(c->sram+S_PARAMETERS,params,14);
   memset(c->sram+S_FG_CALLS,0x77,48);
  }else if(phase==2){
   if(memcmp(expected,c->sram+S_RCPROAM_VM_RAM_TILES,sizeof expected) ||
      memcmp(map,c->sram+S_STRIP_MAP,5) || memcmp(sprite,c->sram+S_STRIP_SPRITE,16) ||
      memcmp(state,c->sram+S_RCPROAM_VM,14) || memcmp(params,c->sram+S_PARAMETERS,14) ||
      c->sram[S_FG_COUNT]!=expected_calls || memcmp(calls,c->sram+S_FG_CALLS,48)){
    fprintf(stderr,"strip pixel/input/foreground-call mismatch in case %u, calls %u/%u\n",cases,c->sram[S_FG_COUNT],expected_calls);return 1;
   }
   cases++;
  }else return 4;
  c->sram[S_PHASE]=0;c->sram[S_GO]=1;
 }
 fprintf(stderr,"material-rows timeout after %u cases\n",cases);return 1;
}
'''
vertical=[(sy,n,py) for sy in range(16) for n in range(1,min(8,16-sy)+1) for py in range(9-n)]
horizontal=[(sx,n) for sx in range(16) for n in range(1,17-sx)]
assert len(vertical)==492 and len(horizontal)==136
for name,values in (('VERTICAL',vertical),('HORIZONTAL',horizontal)):
    native=native.replace('{'+name+'}','{'+','.join('{'+','.join(map(str,v))+'}' for v in values)+'}')
(out/'runner.c').write_text(native)
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];record=cuex_source.fingerprint(src,names);runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-rows-core-') as temp:
    local=Path(temp)
    for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
    for n in names:shutil.copyfile(src/n,local/n)
    run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),out/'runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-rows-sd-') as sd:report=json.loads(run([runner,blob],cwd=sd))
cuex_source.unchanged(src,record)
report.update(aligned_palette=args.aligned,byte_step=args.byte_step,source_byte_step=args.source_byte_step,cuex=record,production_sha256=hashlib.sha256((root/'videoModeRcProAm/m18_blit.s').read_bytes()).hexdigest())
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='cuex'}),flush=True)

