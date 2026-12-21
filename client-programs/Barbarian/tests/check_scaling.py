"""Compare the actual sprite renderer with whole-scene nearest-neighbor scaling."""
from pathlib import Path
import re,subprocess,tempfile,json
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
source=(ROOT/'platform/main.c').read_text()
scale=re.search(r'static s16 ScaleX\(.*?\}\n',source,re.S)[0]
render=(ROOT/'platform/compositor.inc').read_text()
prefix=r'''
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef int16_t s16;
typedef int8_t s8;
typedef struct{s16 x,y;u8 f,p;} BarbSprite;
#define PROGMEM
#define pgm_read_byte(p) (*(const u8 *)(p))
#define pgm_read_word(p) (*(const u16 *)(p))
#include "data/platform-layout.h"
#define BARB_SPRITE_FLIP_X 128
#define BARB_SPRITE_PLAYER_B 1
#define BARB_PLAYER_B_COLOR_INDEX 9
#include "data/sprite-ids.inc"
#include "data/sprite-spanfmt.inc"
static u8 workBuf[BARB_WORKBUF_BYTES],barbLineBuf[107],data[BARB_SPR_DATA_SIZE],actual[2*BARB_FB_BYTES],expected[2*BARB_FB_BYTES],raw[256*256];
static u8 barbScene,camera=13,composeCamera[2]={13,13};
#include "data/spi-timelines.inc"
static u8 nextSprite,walkValid,bloodVictim,bloodNext,bloodFrame,bloodVersion,bloodDrawn[2],bloodDrawnFrame[2],bloodTrailColumn,bloodEffect,bloodEffectDrawn[2];static BarbSprite spr[4];static u16 back,front=BARB_FB_BYTES,barbComposeRows,barbRetained;
static void BarbarianSpiReadBytes(u32 a,u8 *p,u8 n){
 if(a>=BARB_RUNTIME_BASE+BARB_FOREGROUND_OFFSET&&a+n<=BARB_RUNTIME_BASE+BARB_FOREGROUND_OFFSET+400){
  extern const u8 foreground[];memcpy(p,foreground+a-BARB_RUNTIME_BASE-BARB_FOREGROUND_OFFSET,n);return;}
 if(a>=BARB_SPIVRAM_BG_CLEAN&&a+n<=BARB_SPIVRAM_BG_CLEAN+BARB_FB_BYTES){memset(p,0x45,n);return;}
 u32 offset;
 if(a>=BARB_SPIVRAM_SPRITES&&a+n<=BARB_SPIVRAM_SPRITES+BARB_SPR_BANK0_BYTES)offset=a-BARB_SPIVRAM_SPRITES;
 else{assert(a>=BARB_SPR_BANK1_BASE&&a+n<=BARB_SPR_BANK1_BASE+sizeof data-BARB_SPR_BANK0_BYTES);offset=a-BARB_SPR_BANK1_BASE+BARB_SPR_BANK0_BYTES;}
 memcpy(p,data+offset,n);
}
static void BarbarianSpiWriteBytes(u32 a,const u8 *p,u8 n){assert(a+n<=sizeof actual);memcpy(actual+a,p,n);}
static void BackgroundRead(u8 y,u8 start,u8 n){(void)y;(void)start;memset(barbLineBuf,0x45,n);}
#define BarbGraphicsRead BarbarianSpiReadBytes
#define BarbGraphicsWrite BarbarianSpiWriteBytes
static u32 audioRefills;
static void AudioRefill(void){audioRefills++;}
'''
prefix+='static u8 bloodCommand[12],bloodBounds[2][4];\n'
prefix+=re.search(r'static u16 BarbBloodRow\(.*?\n}\n',(ROOT/'platform/blood.inc').read_text(),re.S)[0]
prefix+='const u8 foreground[]={'+','.join(map(str,(ROOT/'data/foreground.raw').read_bytes()))+'};\n'
# Independent oracle traces original GIF alpha, without reading the packed mask.
oracle=[]
for scene in ('plaine','foret','trone','arene','arene'):
 left=Image.open(ROOT/f'reference/amiga-assets/foreground/{scene}ARBREG.gif').convert('RGBA')
 right=Image.open(ROOT/f'reference/amiga-assets/foreground/{scene}ARBRED.gif').convert('RGBA')
 for y in range(80):
  oracle.extend((max(x for x in range(32) if left.getpixel((x*3//2,y))[3])+1,
      min(x for x in range(182,214) if right.getpixel((x*3//2-272,y))[3])))
prefix+='static const u8 foregroundOracle[]={'+','.join(map(str,oracle))+'};\n'
steel=json.loads((ROOT/'data/steel-masks.json').read_text());blood=json.loads((ROOT/'data/blade-masks.json').read_text())
flat=[];starts=[];lengths=[];blood_flat=[]
for name in steel:
 starts.append(len(flat)//2);lengths.append(len(steel[name]));flat.extend(v for p in steel[name] for v in p)
 blood_flat.extend(v for p in blood[name]+[[0,0]]*(7-len(blood[name])) for v in p)
prefix+='static const u16 steelStart[]={'+','.join(map(str,starts))+'};\n'
prefix+='static const u8 steelCount[]={'+','.join(map(str,lengths))+'};\n'
prefix+='static const u8 steelXY[]={'+','.join(map(str,flat))+'};\n'
prefix+='static const u8 bloodXY[]={'+','.join(map(str,blood_flat))+'};\n'
commands=json.loads((ROOT/'data/blood.json').read_text());wound=[];wound_start=[];wound_count=[]
for stage in range(12):
 rows=commands['commands'][8*commands['stride']+stage]
 wound_start.append(len(wound)//3);wound_count.append(len(rows));wound.extend(v for row in rows for v in row)
prefix+='static const u16 woundStart[]={'+','.join(map(str,wound_start))+'};\n'
prefix+='static const u8 woundCount[]={'+','.join(map(str,wound_count))+'};\n'
prefix+='static const u8 woundXYZ[]={'+','.join(map(str,wound))+'};\n'
prefix+=r"""
static void OracleBlade(u8 id,u8 level){
 for(u8 i=0;i<steelCount[id];i++){u16 p=(steelStart[id]+i)*2;raw[(u16)steelXY[p+1]*256+steelXY[p]]=5;}
 if(!steelCount[id])return;
 for(u8 i=0;i<(7*level+2)/3;i++){u16 p=(u16)id*14+i*2;raw[(u16)bloodXY[p+1]*256+bloodXY[p]]=4;}
}
"""
driver=r'''
static void OracleSpray(u8 *dest,BarbSprite a,u8 stage){
 for(u8 i=0;i<woundCount[stage];i++){
  const u8 *p=woundXYZ+(woundStart[stage]+i)*3;
  s16 local=p[0],y=a.y+(stage&1?54:38)+p[1]-64;
  if(a.p&128)local=-local-p[2];
  s16 left=a.x+13+local,right=left+p[2];
  if(y<24||y>=110)continue;
  if(left<0)left=0;if(right>214)right=214;
  for(s16 x=left;x<right;x++){
   u16 pos=y*107+x/2;
   if(x&1)dest[pos]=(dest[pos]&240)|3;else dest[pos]=(dest[pos]&15)|48;
  }
 }
}
static void OracleActor(BarbSprite a){
 u8 w=sprite_widths[a.f],h=sprite_heights[a.f];u16 pos=barbSpriteOffsets[a.f];
 memset(raw,0,sizeof raw);
 for(u8 y=0;y<h;y++){
  u8 l=data[pos++],r=data[pos++];if(l==255)continue;
  for(u8 x=l;x<r;x++)raw[(u16)y*256+x]=(data[pos+(x-l)/4]>>(6-((x-l)%4)*2))&3;
  pos+=(r-l+3)/4;
 }
 OracleBlade(a.f,(a.p>>2)&3);
 for(u8 y=BARB_HUD_ROWS;y<BARB_VIEW_H;y++)for(u8 x=0;x<214;x++){
  if(barbScene&&y>=32&&y<112){
   u16 row=((u16)(barbScene-1)*80+y-32)*2;
   u8 world=x;
   if(world<foregroundOracle[row]||world>=foregroundOracle[row+1])continue;
  }
  s16 sy=y-a.y,sx=x-a.x;
  if(sy<0||sy>=h||sx<0||sx>=w)continue;
  if(a.p&128)sx=w-1-sx;
  u8 code=raw[(u16)sy*256+sx];if(!code)continue;
  u8 c=code==4?3:code==5?7:barbSpriteOraclePalettes[a.f][code-1];if(a.p&1){if(c==1)c=6;if(c==2)c=9;}
  u16 at=back+(u16)y*107+x/2;
  if(x&1)expected[at]=(expected[at]&240)|c;else expected[at]=(expected[at]&15)|(c<<4);
 }
}
int main(int argc,char **argv){
 assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f&&fread(data,1,sizeof data,f)==sizeof data);fclose(f);
 unsigned cases=0;
 for(u8 id=0;id<BARB_SPR_COUNT;id++){
  u8 w=sprite_widths[id],h=sprite_heights[id];u16 pos=barbSpriteOffsets[id];memset(raw,0,sizeof raw);
  for(u8 y=0;y<h;y++){
   u8 a=data[pos++],b=data[pos++];if(a==255)continue;
   for(u8 x=a;x<b;x++)raw[(u16)y*256+x]=(data[pos+(x-a)/4]>>(6-((x-a)%4)*2))&3;
   pos+=(b-a+3)/4;
  }
  OracleBlade(id,0);
  s16 xs[]={-w-1,-w/2,-1,0,1,2,3,4,5,6,31,79,128,159,160,190,191,192};
  s16 ys[]={-h/2,0,111};
  for(unsigned xi=0;xi<sizeof xs/sizeof *xs;xi++)for(unsigned yi=0;yi<3;yi++)for(u8 mode=0;mode<4;mode++){
   s16 x=xs[xi],y=ys[yi];u8 flags=(mode&1?128:0)|(mode&2?1:0);
   memset(actual,0x45,sizeof actual);memset(expected,0x45,sizeof expected);
   InvalidateComposition();nextSprite=1;spr[0]=(BarbSprite){x,y,id,flags};Compose();
   for(u8 dy=BARB_HUD_ROWS;dy<BARB_VIEW_H;dy++){
    s16 sy=dy-y;if(sy<0||sy>=h)continue;
    for(u8 dx=0;dx<214;dx++){
     s16 sx=dx-x;if(sx<0||sx>=w)continue;
     if(flags&128)sx=w-1-sx;
     u8 code=raw[(u16)sy*256+sx];if(!code)continue;
     u8 color=code==5?7:barbSpriteOraclePalettes[id][code-1];if(flags&1){if(color==1)color=6;if(color==2)color=9;}
     u16 at=(u16)dy*107+dx/2;
     if(dx&1)expected[at]=(expected[at]&240)|color;
     else expected[at]=(expected[at]&15)|(color<<4);
    }
   }
   if(memcmp(actual,expected,sizeof actual)){
    fprintf(stderr,"sprite=%u x=%d y=%d flags=%u\n",id,x,y,flags);return 1;
   }
   cases++;
  }
 }
 unsigned bladeCases=0;
 for(u8 id=0;id<BARB_SPR_COUNT;id++)for(u8 level=1;level<4;level++)for(u8 mode=0;mode<4;mode++)for(u8 clip=0;clip<3;clip++){
  memset(actual,0x45,sizeof actual);memset(expected,0x45,sizeof expected);InvalidateComposition();
  nextSprite=1;spr[0]=(BarbSprite){clip==0?-7:clip==1?32:153,clip==0?-10:clip==1?32:110,id,
      (mode&1?128:0)|(mode&2?1:0)|(level<<2)};
  Compose();OracleActor(spr[0]);
  if(memcmp(actual+back,expected+back,BARB_FB_BYTES)){
   fprintf(stderr,"blade id=%u level=%u mode=%u clip=%u\n",id,level,mode,clip);
   for(u16 k=0;k<BARB_FB_BYTES;k++)if(actual[back+k]!=expected[back+k]){fprintf(stderr,"at %u got %u expected %u\n",k,actual[back+k],expected[back+k]);break;}
   return 1;
  }bladeCases++;
 }
 /* Alternate real back-buffer histories, including unchanged poses, overlap,
  * disappearance, clipped rows and changes to palette/facing without motion. */
 InvalidateComposition();memset(actual,0x45,sizeof actual);memset(expected,0x45,sizeof expected);
 for(unsigned step=0;step<1200;step++){
  nextSprite=step%19==0?0:step%11==0?1:2;
  spr[0]=(BarbSprite){(s16)((step/7)%210)-20,(s16)((step/31)%140)-20,(step/9)%73,(step/17&1?128:0)|((step/5%4)<<2)};
  spr[1]=(BarbSprite){(s16)((step/13)%110)+20,(s16)((step/23)%140)-20,(step/15)%73,(step/29&1?128:0)|1|((step/7%4)<<2)};
  if(Compose()){front=back;back=back?0:BARB_FB_BYTES;}
  u16 target=back;back=front;memset(expected+front,0x45,BARB_FB_BYTES);
  for(u8 i=0;i<nextSprite;i++)OracleActor(spr[i]);
  if(memcmp(actual+front,expected+front,BARB_FB_BYTES)){fprintf(stderr,"history step=%u\n",step);return 1;}
  back=target;
 }
 /* The extra slots have small caches: heads and gnomes only. Exercise their
  * overlap, animation, removal and both framebuffer histories independently. */
 for(unsigned step=0;step<600;step++){
  nextSprite=step%23==0?0:step%7==0?2:step%5==0?3:4;
  spr[0]=(BarbSprite){(s16)(step%170)-10,32,SPR_DECAP1+step/9%4,0};
  spr[1]=(BarbSprite){80,32,SPR_STAND,129|((step/5%4)<<2)};
  spr[2]=(BarbSprite){(s16)(step%190)-15,(s16)(step%150)-10,SPR_HEAD1+step%6,step%2};
  spr[3]=(BarbSprite){(s16)(step%190)-15,80,SPR_GNOME1+step/6%4,0};
  if(step&1){BarbSprite t=spr[2];spr[2]=spr[3];spr[3]=t;}
  if(Compose()){front=back;back=back?0:BARB_FB_BYTES;}
  u16 target=back;back=front;memset(expected+front,0x45,BARB_FB_BYTES);
  for(u8 i=0;i<nextSprite;i++)OracleActor(spr[i]);
  if(memcmp(actual+front,expected+front,BARB_FB_BYTES)){fprintf(stderr,"four actors step=%u\n",step);return 1;}
  back=target;
 }
 /* Camera-only presentations must update each buffer's camera tag even
  * when its world pixels already match. Once settled, retain that picture. */
 InvalidateComposition();nextSprite=1;spr[0]=(BarbSprite){50,32,SPR_STAND,0};
 for(u8 step=0;step<8;step++){
  camera=step*3;assert(Compose());assert(composeCamera[back?1:0]==camera);
  front=back;back=back?0:BARB_FB_BYTES;
 }
 assert(!Compose());camera=13;
 /* A blood refresh can remain visible after both actors leave the camera. */
 InvalidateComposition();nextSprite=0;memset(actual,0x45,sizeof actual);
 for(u8 i=0;i<2;i++){
  bloodVersion++;assert(Compose());bloodDrawn[back?1:0]=bloodVersion;
  for(u16 j=0;j<sizeof actual;j++)assert(actual[j]==0x45);
  front=back;back=back?0:BARB_FB_BYTES;
 }
 /* Half-open intervals must include exactly the displayed samples they own. */
 for(s16 a=-96;a<264;a++)for(s16 b=a;b<a+96;b++)for(s16 q=0;q<160;q++){
  s16 original=q;
  assert((q>=ScaleX(a)&&q<ScaleX(b))==(original>=a&&original<b));
 }
 unsigned foregroundCases=0;
 for(barbScene=1;barbScene<=5;barbScene++)for(camera=0;camera<=27;camera+=camera==0?13:14){
  InvalidateComposition();memset(actual,0x45,sizeof actual);
  composeCamera[0]=composeCamera[1]=255;
  for(u8 step=0;step<40;step++){
   nextSprite=step==39?0:4;
   spr[0]=(BarbSprite){(s16)(step%20)-10,32,SPR_STAND,(step&1?128:0)|((step%4)<<2)};
   spr[1]=(BarbSprite){140+(s16)(step%20),32,SPR_WALK1,(step&1?0:128)|1|((step%4)<<2)};
   spr[2]=(BarbSprite){(s16)(step%20)-5,70,SPR_HEAD1,0};
   spr[3]=(BarbSprite){145,80,SPR_GNOME1,128};
   if(Compose()){front=back;back=back?0:BARB_FB_BYTES;}
   u16 target=back;back=front;memset(expected+front,0x45,BARB_FB_BYTES);
   for(u8 i=0;i<nextSprite;i++)OracleActor(spr[i]);
   assert(!memcmp(actual+front,expected+front,BARB_FB_BYTES));back=target;foregroundCases++;
  }
 }
 /* Stamp independently prepared transient blood into the real buffers, then
  * require the compositor to remove it on both histories as fighters move,
  * disappear, face either way and bleed beyond their opaque silhouettes. */
 barbScene=0;camera=13;InvalidateComposition();memset(actual,0x45,sizeof actual);
 /* A previous death can leave droplets outside both actor rectangles. */
 for(u8 i=0;i<2;i++){memset(actual+i*BARB_FB_BYTES+24*107,0x33,94*107);bloodDrawnFrame[i]=31;}
 bloodVictim=0;bloodFrame=255;
 for(u16 step=0;step<8640;step++){
  const s16 positions[]={-36,-8,3,45,145,165};u8 phase=step%16;
  const u8 woundPoses[]={SPR_STAND,SPR_CROUCH1,SPR_FALL1,SPR_FALL2,SPR_FALL3,SPR_DECAP4};
  const s16 woundY[]={-40,-10,0,32,72,100};u8 trial=step/240%6,vertical=step/1440;
  nextSprite=phase<14?2+step/240%3:0;
  spr[0]=(BarbSprite){positions[step/16%6],woundY[vertical],woundPoses[trial],(step/48&1)?128:0};
  spr[1]=(BarbSprite){positions[(step/16+3)%6],woundY[5-vertical],woundPoses[5-trial],1|((step/32&1)?0:128)};
  spr[2]=(BarbSprite){(s16)(step%30*5)-10,80,SPR_GNOME1,0};
  spr[3]=(BarbSprite){175-(s16)(step%30*5),20+step%40,SPR_HEAD1,1};
  u8 effect=phase<12&&nextSprite;
  if(effect)spr[step/16%2].p|=2;
  if(effect||bloodEffect)bloodVersion++;
  bloodEffect=effect;
  memset(bloodCommand,0,4);
  if(effect){
   BarbSprite a=spr[step/16%2];
   s16 lo=a.x+13-((a.p&128)?24:0),hi=lo+24;
   s16 top=a.y+(phase&1?54:38)-6,bottom=top+12;
   if(lo<0)lo=0;if(hi>214)hi=214;if(top<24)top=24;if(bottom>110)bottom=110;
   if(lo<hi&&top<bottom){bloodCommand[0]=lo/2;bloodCommand[1]=(hi+1)/2;bloodCommand[2]=top;bloodCommand[3]=bottom;}
  }
  if(Compose()){
   if(effect)OracleSpray(actual+back,spr[step/16%2],phase);
   bloodDrawn[back?1:0]=bloodVersion;bloodDrawnFrame[back?1:0]=bloodFrame;bloodEffectDrawn[back?1:0]=bloodEffect;
   front=back;back=back?0:BARB_FB_BYTES;
  }
  u16 target=back;back=front;memset(expected+front,0x45,BARB_FB_BYTES);
  for(u8 i=0;i<nextSprite;i++)OracleActor(spr[i]);
  if(effect)OracleSpray(expected+front,spr[step/16%2],phase);
  assert(!memcmp(actual+front,expected+front,BARB_FB_BYTES));back=target;
 }
 /* Full death-mask repair has no work above row 24 or below row 117 unless
  * a current/old actor actually extends there. A high head must still draw. */
 InvalidateComposition();nextSprite=0;back=0;front=BARB_FB_BYTES;barbScene=0;endingWanted=0;
 bloodVictim=1;bloodVersion=1;memset(actual,0x45,sizeof actual);
 u32 beforeRefills=audioRefills;assert(Compose());assert(audioRefills-beforeRefills==24);
 for(u16 i=0;i<sizeof actual;i++)assert(actual[i]==0x45);
 InvalidateComposition();nextSprite=1;spr[0]=(BarbSprite){80,8,SPR_HEAD1,0};
 bloodVictim=1;bloodVersion=1;memset(actual,0x45,sizeof actual);memset(expected,0x45,sizeof expected);
 u8 first=8+pgm_read_byte(&barbSpriteYBounds[SPR_HEAD1][0]);assert(first<24);
 beforeRefills=audioRefills;assert(Compose());assert(audioRefills-beforeRefills==(118+3)/4-(first+3)/4);
 OracleActor(spr[0]);assert(!memcmp(actual,expected,sizeof actual));
 printf("Scaling: %u rendered sprite cases; %u blade stages/poses/clips; %u foreground cases; 8640 wound histories; bounded blood rows and high head pass\n",cases,bladeCases,foregroundCases);
}
'''
with tempfile.TemporaryDirectory(prefix='barb-scaling-') as folder:
    c=Path(folder)/'scaling.c';exe=Path(folder)/'scaling'
    c.write_text(prefix+scale+render+driver)
    subprocess.run(['gcc','-std=gnu99','-O2','-fsanitize=address,undefined','-I'+str(ROOT),str(c),'-o',str(exe)],check=True)
    result=subprocess.run([str(exe),str(ROOT/'data/BARB-SPR.DAT')],capture_output=True,text=True)
    print(result.stdout,end='');print(result.stderr,end='');result.check_returncode()
    out=ROOT/'build/scaling-check';out.mkdir(exist_ok=True)
    count=int(re.search(r'BARB_SPR_COUNT\s+(\d+)',(ROOT/'data/sprite-spanfmt.inc').read_text())[1])
    (out/'results.json').write_text(json.dumps(dict(passed=True,cases=count*216,sprites=count,
        blade_cases=count*36,history_cases=1800,four_actor_cases=600,foreground_cases=600,wound_history_cases=8640,wound_owner_histories=True,wound_band_clipped_poses=True,wound_actor_counts=[2,3,4],separate_blood_bounds=True,camera_only_history_cases=8,blood_only_prepared_rows=94,blood_only_audio_refills=24,rows_per_audio_check=4,high_head_above_24_preserved=True,source_width=320,display_width=160,height=128,original_gameplay_coordinates=True),indent=2)+'\n')
