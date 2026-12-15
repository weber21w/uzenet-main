"""Whole-butterfly admission, sparse cells, original pixels, ABI and HUD oracle."""
from pathlib import Path
import hashlib,json,subprocess,sys,tempfile,shutil
from PIL import Image
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'tools'))
import cuex_source
src=cuex_source.select();out=root/'tests/build/butterfly59-unit';out.mkdir(parents=True,exist_ok=True)
(out/'results.json').write_text('{"passed":false}\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
text=(root/'assembly/game.s').read_text();a=text.index('jnb_update_hud:\n');b=text.index('\n\t.size\tjnb_update_hud,',a)
(out/'hud.s').write_text('.text\n__SP_H__=0x3e\n__SP_L__=0x3d\n__zero_reg__=1\n.global jnb_update_hud\n'+text[a:b]+'\n')
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc','-mmcu=atmega644','-Os','-fno-common','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',root/'tests/avr_butterfly_test.c',root/'tests/avr_core_abi.S',root/'gameplay/jnb_butterfly.s',out/'hud.s','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
symbols={a[2]:int(a[0],16) for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
image=Image.open(root/'data/resources/png/sprites.png').convert('RGBA');frames=[]
for frame in range(6):
 n=156+frame;values=[]
 for y in range(8):
  for x in range(8):
   r,g,b,a=image.getpixel(((n%2)*8+x,(n//2)*8+y));v=((b>>6)<<6)|((g>>5)<<3)|(r>>5)
   values.append(207 if a<128 or v in (199,207) else v)
 frames.append(values)
native=(root/'tests/avr_core_runner.c').read_text().split('static unsigned read32')[0]
for n in ['phase','go','core_result','camera_px','camera_py','jnb_frame_counter','jnb_un_stage','rcproam_vm_ram_tile_used','rcproam_vm_row_stream','rcproam_vm_row_start','m18_raster_run_count','rcproam_vm_ram_tiles','bf_lines','bf_refresh','bf_reads','bf_length','bf_state','jnb_butterfly_drawn','player','hud_score_cache','bf_hud_hidden','bf_hud_calls']:
 native+=f'#define S_{n.upper()} {symbols[n]&4095}\n'
native+='static const unsigned char artwork[6][64]={'+','.join('{'+','.join(map(str,f))+'}' for f in frames)+'};\n'
native+=r'''
static unsigned rng=59,cases,draws,blocked,reused,clipped,budgeted;
static unsigned char expected[2304],stream[256],starts[24],cache[4];
static unsigned expected_used,expected_length,expected_flag,expected_new,expected_hud;
static int cells[24][31];
static unsigned rand32(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void fail(const char *s){fprintf(stderr,"butterfly %s case=%u\n",s,cases);exit(2);}
static unsigned run_at(unsigned y,unsigned runs){unsigned r=0;while(r+1<runs && starts[r+1]<=y)r++;return r;}
static unsigned make_stream(unsigned runs){
 unsigned at=0;
 memset(stream,167,sizeof stream);
 for(unsigned r=0;r<runs;r++){
  unsigned previous=0;
  for(unsigned x=0;x<31;x++)if(cells[r][x]>=0){stream[at++]=x-previous;stream[at++]=cells[r][x];previous=x+1;}
  stream[at++]=255;stream[at++]=0;
 }
 return at;
}
int main(int argc,char **argv){
 cu_state_cpu_t *c=cu_avr_get_state();memset(c->crom,255,sizeof c->crom);
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;fread(c->crom,1,sizeof c->crom,f);fclose(f);
 cu_avr_autofuse(FALSE);cu_avr_reset();
 for(unsigned steps=0;steps<16000000;steps++){
  cu_avr_run();if(c->sram[S_CORE_RESULT]){
   unsigned result=c->sram[S_CORE_RESULT];printf("{\"passed\":%s,\"cases\":%u,\"drawn\":%u,\"capacity_skips\":%u,\"reused_cells\":%u,\"clipped\":%u,\"budget_skips\":%u}\n",result==165?"true":"false",cases,draws,blocked,reused,clipped,budgeted);
   return result==165 && cases==42752 && draws && blocked && reused && clipped && budgeted?0:1;
  }
  unsigned phase=c->sram[S_PHASE];if(!phase)continue;
  if(cases>=41984){
   unsigned k=cases-41984,score=k/3,mode=k%3;
   if(phase==1){
    expected_hud=mode==0?4:0;c->sram[S_BF_HUD_HIDDEN]=mode==2;c->sram[S_BF_HUD_CALLS]=0;
    for(unsigned i=0;i<4;i++){unsigned v=(score+i*37)&255;c->sram[S_PLAYER+i*14+11]=v;cache[i]=mode==1?v%100:255;c->sram[S_HUD_SCORE_CACHE+i]=cache[i];if(!mode)cache[i]=v%100;}
   }else{
    if(memcmp(cache,c->sram+S_HUD_SCORE_CACHE,4) || c->sram[S_BF_HUD_CALLS]!=expected_hud)fail("HUD cache/call mismatch");cases++;
   }
  }else if(phase==1){
   unsigned n=cases,random=n>=37888,frame=random?rand32()&255:n/(37*4),used=random?rand32()%37:(n/4)%37,layout=n%4;
   unsigned cx=random?rand32()%113:0,cy=random?rand32()%97:0,lines=random?(unsigned[]){0,15,16,20,255}[n%5]:20;
   unsigned t=(frame&128)?(~frame)&255:frame,wx=random?16+rand32()%335:64+t,wy=random?rand32()%256:112+(t>>4),tx=wx>>3;
   unsigned image=(frame>>2)&7;if(image>=6)image=10-image;
   c->sram[S_BF_STATE]=0;c->sram[S_BF_STATE+1]=wx;c->sram[S_BF_STATE+2]=wx>>8;
   c->sram[S_BF_STATE+7]=0;c->sram[S_BF_STATE+8]=wy;c->sram[S_BF_STATE+9]=0;
   c->sram[S_BF_STATE+16]=image|(frame&128);
   int col=(int)tx-(int)(cx>>3),sy=(int)wy-(int)cy;
   unsigned runs=0;memset(starts,255,sizeof starts);starts[runs++]=0;
   for(unsigned y=8-(cy&7);y<160;y+=8)starts[runs++]=y;
   starts[runs++]=160;
   memset(cells,255,sizeof cells);
   unsigned nx=(wx&7)?2:1,ny=(wy&7)?2:1,rr[2];
   for(unsigned y=0;y<ny;y++){int at=(wy&~7)+y*8-(int)cy;rr[y]=run_at(at<0?0:at,runs);}
   unsigned allocated=0;
   if(col>=2 && col<=28 && sy>=0){
    for(unsigned y=0;y<ny;y++)for(unsigned x=0;x<nx;x++)if(layout && (layout==1 || ((y*2+x+layout)&1)) && allocated<used)cells[rr[y]][col+x]=allocated++;
   }
   while(allocated<used){unsigned r=rand32()%(runs-1),x=rand32()%31;if(cells[r][x]>=0)continue;
    if(!layout && sy>=0 && col>=2 && col<=28 && ((r==rr[0] || (ny==2 && r==rr[1])) && x>=(unsigned)col && x<(unsigned)col+nx))continue;
    cells[r][x]=allocated++;
   }
   expected_length=make_stream(runs);
   memcpy(c->sram+S_RCPROAM_VM_ROW_STREAM,stream,256);memcpy(c->sram+S_RCPROAM_VM_ROW_START,starts,24);
   for(unsigned k=0;k<2304;k++)expected[k]=(k*13+cases*7)^90;
   memcpy(c->sram+S_RCPROAM_VM_RAM_TILES,expected,2304);
   c->sram[S_CAMERA_PX]=cx;c->sram[S_CAMERA_PY]=cy;c->sram[S_JNB_FRAME_COUNTER]=frame;c->sram[S_JNB_UN_STAGE]=3;
   c->sram[S_RCPROAM_VM_RAM_TILE_USED]=used;c->sram[S_M18_RASTER_RUN_COUNT]=runs;c->sram[S_BF_LINES]=lines;
   c->sram[S_BF_REFRESH]=c->sram[S_BF_READS]=0;c->sram[S_BF_LENGTH]=expected_length;c->sram[S_JNB_BUTTERFLY_DRAWN]=255;
   expected_used=used;expected_flag=expected_new=0;
   if(used==36)blocked++;
   else if(col<2 || col>28 || sy<0 || sy>152)clipped++;
   else if(lines<16)budgeted++;
   else{
    unsigned missing=0;for(unsigned y=0;y<ny;y++)for(unsigned x=0;x<nx;x++)missing+=cells[rr[y]][col+x]<0;
    if(used+missing>36)blocked++;
    else{
     expected_flag=1;expected_new=missing;draws++;
     for(unsigned y=0;y<ny;y++)for(unsigned x=0;x<nx;x++){
      int *id=&cells[rr[y]][col+x];
      if(*id>=0){reused++;continue;}*id=expected_used++;
      for(unsigned py=0;py<8;py++)for(unsigned px=0;px<8;px++)expected[*id*64+py*8+px]=(((wy&~7)+y*8+py)*7+(tx*8+x*8+px)*11)&255;
     }
     for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++)if(artwork[image][y*8+((frame&128)?7-x:x)]!=207){
      unsigned yy=(wy&7)+y,xx=(wx&7)+x,id=cells[rr[yy>>3]][col+(xx>>3)];
      expected[id*64+(yy&7)*8+(xx&7)]=artwork[image][y*8+((frame&128)?7-x:x)];
     }
     expected_length=make_stream(runs);
    }
   }
  }else if(phase==2){
   if(c->sram[S_JNB_BUTTERFLY_DRAWN]!=expected_flag || c->sram[S_RCPROAM_VM_RAM_TILE_USED]!=expected_used ||
      c->sram[S_BF_READS]!=expected_new || c->sram[S_BF_REFRESH]!=(expected_new!=0))fail("admission/refresh mismatch");
   if(memcmp(expected,c->sram+S_RCPROAM_VM_RAM_TILES,2304))fail("pixel/guard mismatch");
   if(memcmp(stream,c->sram+S_RCPROAM_VM_ROW_STREAM,256))fail("sparse stream mismatch");
   if(memcmp(starts,c->sram+S_RCPROAM_VM_ROW_START,24))fail("run starts changed");
   cases++;
  }else return 4;
  c->sram[S_PHASE]=0;c->sram[S_GO]=1;
 }
 fail("timeout");return 1;
}
'''
(out/'runner.c').write_text(native)
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];record=cuex_source.fingerprint(src,names)
runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-butterfly-core-') as tmp:
 local=Path(tmp);stub=local/'stub/SDL2';stub.mkdir(parents=True);(stub/'SDL.h').write_text('/* CPU only */\n')
 for f in src.glob('*.h'):shutil.copyfile(f,local/f.name)
 for n in names:shutil.copyfile(src/n,local/n)
 run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),out/'runner.c',*[local/n for n in names],'-o',runner])
 with tempfile.TemporaryDirectory(prefix='jnb-butterfly-sd-') as sd:report=json.loads(run([runner,blob],cwd=sd))
cuex_source.unchanged(src,record);assert report['passed'] and report['cases']==42752
report.update(cuex=record,production_sha256=hashlib.sha256((root/'gameplay/jnb_butterfly.s').read_bytes()).hexdigest())
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='cuex'}))
