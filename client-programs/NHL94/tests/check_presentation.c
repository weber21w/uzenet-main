#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "presentation.h"
extern uint8_t host_input[28],snapshot[280],native_stoppage,native_pen_count;
extern uint32_t model_fault;
extern int nhl_native_main(void),native_icon_target(int,unsigned);
extern void nhl_test_publish(void),nhl_test_award(unsigned,unsigned,unsigned);
static uint8_t *packed;static unsigned bytes;
int __flash_read(unsigned off,void*out,unsigned n){if(off<0x40000||off-0x40000>bytes||n>bytes-(off-0x40000))return -1;memcpy(out,packed+off-0x40000,n);return 0;}
#define REQUIRE(x) do{if(!(x)){fprintf(stderr,"presentation line %u: %s\n",__LINE__,#x);exit(1);}}while(0)
static void reset(void){memset(host_input,0,28);host_input[8]=1;host_input[9]=15;host_input[10]=1;host_input[16]=4;host_input[18]=11;host_input[19]=10;host_input[21]=1;host_input[22]=2;host_input[25]=1;nhl_native_main();host_input[8]=0;}
static void tick(void){memset(host_input,0,8);nhl_native_main();REQUIRE(!model_fault);}
static void save(const char*folder,const char*name){char path[1024];snprintf(path,sizeof(path),"%s/%s.bin",folder,name);nhl_test_publish();FILE*f=fopen(path,"wb");REQUIRE(f);REQUIRE(fwrite(snapshot,1,280,f)==280);fclose(f);}
static int setup(unsigned seat){
 reset();tick();int first=seat&1?6:0,carrier=first+1;
 g.gmclock=0;g.sflags=0;g.dumpinplayer=0xffff;g.Vpos=g.Hpos=0;g.sfhormode=0;
 for(int s=0;s<4;s++)g.c1playernum[s]=0xffff;
 for(int o=0;o<12;o++){
  g.position[o]=(o%6)?o%6:0;g.pflags[o]=g.pfalock[o]=g.pfnc[o]=0;g.playerpad[o]=0xffff;
  g.Xpos[o]=-84+(o%6)*28;g.Ypos[o]=-64+(o%6)*20;g.Xvel[o]=g.Yvel[o]=0;
 }
 g.c1playernum[seat]=2*carrier;g.playerpad[carrier]=2*seat;g.curobj=2*carrier;
 g.puckc=2*carrier;g.puckz=0;g.passReceiverPlayerNum=0xffff;
 int16_t hx,hy;GetHot(carrier,&hx,&hy);g.Xpos[14]=g.Xpos[carrier]+hx;g.pucky[0]=g.Ypos[carrier]+hy;g.PadRaw1[seat]=0x20;
 return carrier;
}
int main(int argc,char**argv){
 REQUIRE(argc==3);FILE*f=fopen(argv[1],"rb");REQUIRE(f);fseek(f,0,SEEK_END);bytes=ftell(f);rewind(f);packed=malloc(bytes);REQUIRE(fread(packed,1,bytes,f)==bytes);fclose(f);
 reset();unsigned face=0,drop=0;
 for(unsigned n=0;n<500;n++){
  tick();if((g.sflags&0x100)&&g.fofdata[0]==7&&!face){save(argv[2],"faceoff");face=1;}
  if((g.sflags&0x100)&&g.fofdata[0]>=9&&!drop){save(argv[2],"faceoff-drop");drop=1;}
  if(face&&drop&&!(g.sflags&0x100))break;
 }
 REQUIRE(face&&drop);REQUIRE(!native_stoppage);
 const unsigned keys[4]={0x8000,0x80,0x4000,0x40};unsigned passes=0;
 for(unsigned seat=0;seat<4;seat++)for(unsigned slot=0;slot<4;slot++){
  int carrier=setup(seat),target=native_icon_target(carrier,slot);REQUIRE(target>=0&&target/6==carrier/6&&target!=carrier&&g.position[target]);
  nhl_test_publish();REQUIRE(snapshot[VIEW_FLAGS]&VIEW_ICON_PASS);REQUIRE(snapshot[VIEW_ICON_SEAT]==seat);
  REQUIRE(((snapshot[slot<2?VIEW_ICON_BA:VIEW_ICON_YX]>>((slot&1)*4))&15)==target);
  unsigned before=r16(RAM_OFF_tmpassatt+(seat&1)*2);g.PadRaw1[seat]|=keys[slot];
  doinput(carrier,8,keys[slot],keys[slot],g.PadRaw1[seat],seat*2+2,carrier);
  REQUIRE(g.passReceiverPlayerNum==2*target);REQUIRE(g.puckc==-1);REQUIRE(r16(RAM_OFF_tmpassatt+(seat&1)*2)==before+1);REQUIRE(g.puckvx[0]||g.puckvy[0]);REQUIRE(g.pfalock[carrier]);REQUIRE(!model_fault);passes++;
 }
 int carrier=setup(0);g.PadRaw1[0]=0x8000;doinput(carrier,8,0x8000,0x8000,0x8000,2,carrier);REQUIRE(g.sflags&sfspdir);REQUIRE(g.puckc==2*carrier);
 carrier=setup(0);g.position[2]=0x8000;g.pflags[3]=0x1000;REQUIRE(native_icon_target(carrier,0)==4&&native_icon_target(carrier,1)==5&&native_icon_target(carrier,2)<0);
 carrier=setup(0);g.pfalock[carrier]=1;nhl_test_publish();REQUIRE(!(snapshot[VIEW_FLAGS]&VIEW_ICON_PASS));
 carrier=setup(0);g.PadRaw1[0]=0;nhl_test_publish();REQUIRE(!(snapshot[VIEW_FLAGS]&VIEW_ICON_PASS));
 carrier=setup(0);save(argv[2],"icon-passing");
 struct G frozen=g;uint16_t seed0=g.seed[0],seed1=g.seed[1];
 for(unsigned n=0;n<100;n++){nhl_test_publish();REQUIRE(!memcmp(&g,&frozen,sizeof(g)));}
 REQUIRE(g.seed[0]==seed0&&g.seed[1]==seed1);
 g.PadRaw1[0]=0;g.puckc=-1;g.Xpos[14]=0;g.pucky[0]=-40;g.puckz=40;save(argv[2],"airborne-puck");REQUIRE(snapshot[VIEW_FLAGS]&VIEW_AIRBORNE);REQUIRE(snapshot[VIEW_GROUND_Y]-snapshot[61]==20);
 g.puckz=0;nhl_test_publish();REQUIRE(!(snapshot[VIEW_FLAGS]&VIEW_AIRBORNE));
 for(unsigned i=0;i<2;i++){
  g.gmclock=0;g.sflags=0;w16(PenBuf,(3<<8)|(i?PenOffsides:PenIcing));Stop4Pen(PenBuf+2);
  REQUIRE(g.gmclock&&native_stoppage==(i?PenOffsides:PenIcing));save(argv[2],i?"off-sides":"icing");REQUIRE(snapshot[VIEW_WHISTLE]==native_stoppage);
 }
 // Actual assessed penalties retain jersey BCD conversion, team and minutes.
 carrier=setup(0);for(unsigned n=0;n<32;n++)w16(PenBuf+n*2,0);
 w16(RAM_OFF_rostnum+6,0x27);AddPenalty2(3,PenTripping);Stop4Pen(PenBuf+2);
 nhl_test_publish();REQUIRE(native_pen_count==1);REQUIRE(snapshot[14]&VIEW_PENALTIES);REQUIRE(snapshot[26]==PenTripping&&snapshot[30]==27&&snapshot[34]==2);
 save(argv[2],"penalty-minor");nhl_test_award(PenBuf,PenTripping,2);REQUIRE(native_pen_count==1);
 carrier=setup(0);for(unsigned n=0;n<32;n++)w16(PenBuf+n*2,0);
 w16(RAM_OFF_rostnum+6,0x27);w16(RAM_OFF_rostnum+18,0x12);
 AddPenalty2(3,PenFighting);AddPenalty2(9,PenFighting2);Stop4Pen(PenBuf+2);nhl_test_publish();
 REQUIRE(native_pen_count==2);REQUIRE(snapshot[26]==PenFighting&&snapshot[30]==27&&snapshot[34]==5);
 REQUIRE(snapshot[38]==PenFighting2&&snapshot[42]==12&&snapshot[46]==(128|5));save(argv[2],"penalty-fighting");
 carrier=setup(0);for(unsigned n=0;n<32;n++)w16(PenBuf+n*2,0);
 const unsigned players[4]={1,2,7,8},jerseys[4]={0x15,0x27,0x12,0x31},codes[4]={PenCharging,PenSlashing,PenInterference,PenHolding};
 for(unsigned n=0;n<4;n++){w16(RAM_OFF_rostnum+players[n]*2,jerseys[n]);AddPenalty2(players[n],codes[n]);}
 Stop4Pen(PenBuf+2);nhl_test_publish();REQUIRE(native_pen_count==4);REQUIRE((snapshot[14]>>5&3)==3&&snapshot[14]&VIEW_PENALTY_MORE);save(argv[2],"penalty-page1");
 g.Vcount[0]+=120;nhl_test_publish();REQUIRE((snapshot[14]>>5&3)==1);REQUIRE(snapshot[26]==PenHolding&&snapshot[30]==31&&snapshot[34]==(128|2));save(argv[2],"penalty-page2");
 frozen=g;seed0=g.seed[0];seed1=g.seed[1];for(unsigned n=0;n<100;n++)nhl_test_publish();REQUIRE(!memcmp(&g,&frozen,sizeof(g))&&g.seed[0]==seed0&&g.seed[1]==seed1);
 reset();REQUIRE(!native_pen_count);
 carrier=setup(0);g.PadRaw1[0]=0;g.gmclock=0;g.sflags=0;g.puckc=-1;g.Xpos[12]=g.Xpos[13]=0;g.Ypos[12]=268;g.Ypos[13]=-268;
 for(unsigned side=0;side<2;side++){
  g.Vpos=side?-216:240;g.Xpos[14]=0;g.pucky[0]=side?-240:240;g.puckz=0;
  for(unsigned o=0;o<12;o++)g.Ypos[o]=(int16_t)(g.Vpos-40+(o%6)*16);
  save(argv[2],side?"arena-south":"arena-north");
 }
 puts("{\"passed\":true,\"four_seat_icon_passes\":16,\"normal_pass_preserved\":true,\"ineligible_targets_excluded\":true,\"locked_and_released_icons_hidden\":true,\"faceoff_and_drop_frames\":true,\"whistle_reasons\":true,\"penalty_type_jersey_team_minutes\":true,\"coincidental_major_penalties\":true,\"penalty_pagination\":true,\"airborne_shadow_height\":true,\"presentation_does_not_change_physics_or_rng\":true}");return 0;
}
