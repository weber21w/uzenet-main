"""Real AVR mask collector versus independent native visible-pixel coverage."""
from pathlib import Path
import argparse,hashlib,json,subprocess,tempfile,shutil,sys
parser=argparse.ArgumentParser();parser.add_argument('--output',type=Path);args=parser.parse_args()
root=Path(__file__).resolve().parents[1];out=(args.output or root/'tests/build/collect62-opaque').resolve();out.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(root/'tools'));import cuex_source
src=cuex_source.select();stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
(out/'results.json').write_text('{"passed":false}\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc','-mmcu=atmega644','-Os','-DM18_OPAQUE_CELLS=1','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',root/'tests/avr_opaque_collect_test.c',root/'tests/avr_opaque_collect_abi.S','-x','assembler-with-cpp',root/'videoModeRcProAm/m18_collect.s','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
syms={a[2]:int(a[0],16) for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
native=(root/'tests/avr_core_runner.c').read_text().split('static unsigned read32')[0]
native+=''.join(f'#define S_{n.upper()} {syms[n]&4095}\n' for n in ('phase','go','result','parameters','opaque_sprites','opaque_active','opaque_columns','opaque_map','m18_sprite_overflow','returned'))
native+=f'#define MASKS {syms["jnb_m18_player_masks"]}\n'
native+=r'''
static void put16(unsigned char *p,unsigned v){p[0]=v;p[1]=v>>8;}
static unsigned word(const unsigned char *p){return p[0]|(p[1]<<8);}
static unsigned random_state=1;
static unsigned rnd(void){random_state^=random_state<<13;random_state^=random_state>>17;random_state^=random_state<<5;return random_state;}
int main(int argc,char **argv){
 cu_state_cpu_t *c=cu_avr_get_state();memset(c->crom,255,sizeof c->crom);
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;fread(c->crom,1,sizeof c->crom,f);fclose(f);
 cu_avr_autofuse(FALSE);cu_avr_reset();unsigned cases=0,expected_return,expected_overflow;
 unsigned char active[6],cols[14],map[33],sprites[64],params[5];
 for(unsigned steps=0;steps<20000000;steps++){
  cu_avr_run();unsigned status=c->sram[S_RESULT];
  if(status){printf("{\"passed\":%s,\"cases\":%u,\"status\":%u}\n",status==165?"true":"false",cases,status);return status==165 && cases==578441?0:1;}
  unsigned phase=c->sram[S_PHASE];if(!phase)continue;
  if(phase==1){
   memset(sprites,0,sizeof sprites);unsigned n=4,view=1,line=64,rows=8,fine=cases&7;
   for(unsigned k=0;k<4;k++){
    unsigned char *s=sprites+k*16;int x=48*k+(cases&7),y=56+k;
    if(cases<65536 && !k)x=(int16_t)cases;
    if(cases>=65536 && cases<131072 && !k)y=(int16_t)(cases-65536);
    put16(s,x);put16(s+2,y);s[4]=s[5]=16;put16(s+8,1);
    put16(s+10,MASKS+((cases+k)%9)*32);s[7]=(cases&8)?2:0;s[14]=(cases>>4)&3;s[15]=1;
   }
   if(cases>=131072 && cases<573440){
    unsigned g=cases-131072;int xs[]={-16,-15,-8,-1,0,1,223,224,225,232,239,240};
    int x=xs[g%12];g/=12;rows=1+g%8;g/=8;unsigned sy=g%16;g/=16;
    unsigned flags=g%4;g/=4;fine=g%8;g/=8;unsigned image=g%9;
    n=1;put16(sprites,x);put16(sprites+2,64-sy);sprites[14]=flags;put16(sprites+10,MASKS+image*32);
   }else if(cases>=573440 && cases<578440){
    n=rnd()%5;view=rnd()%16;line=rnd()%161;rows=1+rnd()%8;fine=rnd()%8;
    for(unsigned k=0;k<4;k++){
     unsigned char *s=sprites+k*16;put16(s,(int)(rnd()%281)-20);put16(s+2,(int)(rnd()%201)-20);
     s[4]=rnd()%18;s[5]=rnd()%18;put16(s+8,rnd()%5?1:0);
     put16(s+10,rnd()%3?MASKS+(rnd()%9)*32:0);s[7]=rnd()%4;s[14]=rnd()%4;s[15]=rnd()%16;
    }
   }
   params[0]=n;params[1]=view;params[2]=line;params[3]=rows;params[4]=fine;
   memset(active,0xa5,sizeof active);memset(cols,0x5a,sizeof cols);memset(map,0x3c,sizeof map);
   memcpy(c->sram+S_OPAQUE_ACTIVE,active,sizeof active);memcpy(c->sram+S_OPAQUE_COLUMNS,cols,sizeof cols);memcpy(c->sram+S_OPAQUE_MAP,map,sizeof map);
   memcpy(c->sram+S_OPAQUE_SPRITES,sprites,sizeof sprites);memcpy(c->sram+S_PARAMETERS,params,sizeof params);
   expected_overflow=c->sram[S_M18_SPRITE_OVERFLOW]=(cases&1)?128:0;
   unsigned touched[31]={0},ac=0,cc=0;
   for(unsigned k=0;k<n;k++){
    unsigned char *s=sprites+k*16;int x=(int16_t)word(s),y=(int16_t)word(s+2),w=s[4],h=s[5];
    if(!(s[15]&view))continue;
    if(!word(s+8) || w<1 || w>16 || h<1 || h>16){if(word(s+8)||w||h)expected_overflow=1;continue;}
    if((int16_t)(y+h-1)<(int)line || y>=(int)(line+rows))continue;
    int left=(int16_t)(fine+x),right=(int16_t)(left+w-1);
    if(left<(int)fine)left=fine;if(right>(int)(fine+239))right=fine+239;if(left>right)continue;
    unsigned local[31]={0},any=0;
    if(w==16 && h==16 && word(s+10) && (s[7]==0 || s[7]==2)){
     for(int yy=0;yy<16;yy++)for(int xx=0;xx<16;xx++){
      if(y+yy<(int)line || y+yy>=(int)(line+rows) || x+xx<0 || x+xx>=240)continue;
      unsigned rx=(s[14]&1)?15-xx:xx,ry=(s[14]&2)?15-yy:yy;
      if(c->crom[word(s+10)+ry*2+rx/8]&(128>>(rx&7)))local[(fine+x+xx)/8]=any=1;
     }
    }else for(int col=left/8;col<=right/8;col++)local[col]=any=1;
    if(!any)continue;
    active[1+ac++]=k;
    for(int col=left/8;col<=right/8;col++)map[col+1]=255;
    for(unsigned col=0;col<31;col++)if(local[col])touched[col]=1;
   }
   for(unsigned col=0;col<31;col++)if(touched[col])cols[1+cc++]=col;
   expected_return=cc|(ac<<8);
  }else if(phase==2){
   if(memcmp(active,c->sram+S_OPAQUE_ACTIVE,sizeof active) || memcmp(cols,c->sram+S_OPAQUE_COLUMNS,sizeof cols) ||
      memcmp(map,c->sram+S_OPAQUE_MAP,sizeof map) || memcmp(sprites,c->sram+S_OPAQUE_SPRITES,sizeof sprites) ||
      memcmp(params,c->sram+S_PARAMETERS,sizeof params) || expected_overflow!=c->sram[S_M18_SPRITE_OVERFLOW] ||
      expected_return!=word(c->sram+S_RETURNED)){
    fprintf(stderr,"opaque coverage/input/guard mismatch case %u return %u/%u\n",cases,word(c->sram+S_RETURNED),expected_return);return 1;
   }
   cases++;
  }else return 4;
  c->sram[S_PHASE]=0;c->sram[S_GO]=1;
 }
 fprintf(stderr,"opaque collector timeout after %u cases\n",cases);return 1;
}
'''
(out/'runner.c').write_text(native)
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];record=cuex_source.fingerprint(src,names);runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-opaque-core-') as temp:
    local=Path(temp)
    for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
    for n in names:shutil.copyfile(src/n,local/n)
    run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),out/'runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-opaque-sd-') as sd:report=json.loads(run([runner,blob],cwd=sd))
cuex_source.unchanged(src,record)
assert report['passed'] and report['cases']==578441
report.update(cuex=record,production_sha256=hashlib.sha256((root/'videoModeRcProAm/m18_collect.s').read_bytes()).hexdigest())
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='cuex'}),flush=True)
