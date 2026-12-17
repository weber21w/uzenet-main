/* Deterministic test scenes run through the actual AVR control/game code. */
#define main base_fixture_main
#include "emulator_smoke.c"
#undef main
#include <assert.h>
static uint8_t old_block[32];
static unsigned kind,passes_checked,charged_checked,held_checked,failed;
static unsigned ui_scene,ui_texts,ui_frames,stats_texts,ui_render_scene;
static uint8_t old_settings[5];
static uint8_t ui_ink[WIDTH*HEIGHT];
static void layout_scene(cu_state_cpu_t*c){
 ui_render_scene=ui_scene;
 c->sram[ENG_ADDR+GAMESTATE]=0;c->sram[ENG_ADDR+LOBBY_SELECTION]=0;
 c->sram[ENG_ADDR+CONFIGURED]=1;c->sram[ENG_ADDR+READY]=10;
 c->sram[ENG_ADDR+SESSION_PLAYERS]=4;
 c->sram[ENG_ADDR+SETTINGS+3]=c->sram[ENG_ADDR+SETTINGS+4]=2;
 putword(c,ENG_ADDR+MENU,ui_scene==1?NET_MENU:ui_scene==2?OPTIONS_MENU:ui_scene>=102?RECORDS_MENU:MAIN_MENU);
 if(ui_scene==3)c->sram[ENG_ADDR+GAMESTATE]=4;
 if(ui_scene==4||ui_scene==5){
  c->sram[ENG_ADDR+GAMESTATE]=2;
  c->sram[ENG_ADDR+SESSION_PLAYERS]=ui_scene==4?2:4;
 }
 if(ui_scene>=102){ // No records yet, then three-digit ones.
  uint8_t*e=cu_avr_get_state()->eepr+32;memset(e,0,32);e[0]=e[1]=0x42;
  if(ui_scene==103){const uint8_t d[]={66,1,0,0,0,2,65,0,255,188,107,99,0x9c,1};memcpy(e+2,d,14);e[2+14]=0x5a;for(int i=8;i<14;i++)e[2+14]^=d[i];}
 }else if(ui_scene>=6){
  unsigned n=ui_scene>=54?ui_scene-54:ui_scene-6;
  if(ui_scene>=54){
   c->sram[ENG_ADDR+LOBBY_SELECTION]=1;c->sram[ENG_ADDR+TEAMS+SCORE]=3;c->sram[ENG_ADDR+TEAMS+TEAM_SIZE+SCORE]=2;
   const unsigned samples[4]={0,255,127,200};
   for(unsigned t=0;t<2;t++)for(unsigned i=0;i<4;i++)c->sram[ENG_ADDR+TEAMS+t*TEAM_SIZE+STATS+i]=samples[(i+t)%4];
   putword(c,ENG_ADDR+TEAMS+POSSESSION,n%3==2?18000:n%3==1?1:0);
   putword(c,ENG_ADDR+TEAMS+TEAM_SIZE+POSSESSION,n%3==1?2:0);
  }
  c->sram[ENG_ADDR+GAMESTATE]=3;
  c->sram[ENG_ADDR+SETTINGS+3]=(n/3)/4;c->sram[ENG_ADDR+SETTINGS+4]=(n/3)%4;
  const char* scores[]={"4-2","12-34","255-255"};
  memcpy(c->sram+ENG_ADDR+MATCH,scores[n%3],strlen(scores[n%3])+1);
 }
}
static void audit_text(cu_state_cpu_t*c){
 unsigned font=c->iors[22]|c->iors[23]<<8,text=c->iors[20]|c->iors[21]<<8;
 int x=(int16_t)(c->iors[18]|c->iors[19]<<8),y=(int16_t)(c->iors[16]|c->iors[17]<<8);
 unsigned data=c->crom[font]|c->crom[font+1]<<8,w=c->crom[font+2],h=c->crom[font+3];
 unsigned spacing=c->crom[font+4],space=c->crom[font+5],stride=(w+7)/8;
 ui_texts++;
 if(ui_render_scene>=54 && ui_render_scene<102 && y>=28 && y<=64 && (x==8||x==104)){
  unsigned row=(y-28)/9,t=x==104,n=ui_render_scene-54;
  const unsigned samples[4]={0,255,127,200};
  unsigned expected=row<4?samples[(row+t)%4]:(t?2:3);
  char expected_text[5],actual[5];snprintf(expected_text,sizeof expected_text,"%u",expected);
  for(unsigned j=0;j<4;j++)actual[j]=c->sram[(text+j)&4095];actual[4]=0;
  if(!c->iors[12] || strcmp(actual,expected_text))fprintf(stderr,"Stats UI scene=%u x=%d y=%d actual=%.4s expected=%s\n",ui_render_scene,x,y,actual,expected_text);
  assert(c->iors[12] && !strcmp(actual,expected_text));stats_texts++;
 }

 for(unsigned guard=0;guard<40;guard++){
  unsigned ch=c->iors[12]?c->sram[(text++)&4095]:c->crom[text++];if(!ch)return;
  if(ch==' '){x+=space;continue;}
  unsigned index=ch=='!'?0:ch=='-'?1:ch==':'?2:ch>='0'&&ch<='9'?3+ch-'0':ch>='A'&&ch<='Z'?13+ch-'A':0;
  if(w==15)index=c->crom[LARGE_FONT_MAP+index];
  for(unsigned row=0;row<h;row++)for(unsigned col=0;col<w;col++){
   if(!(c->crom[data+index*stride*h+row*stride+col/8]&(128>>(col&7))))continue;
   int px=x+col,py=y+row;
   if(px<8||px>=WIDTH-8||py<0||py>=HEIGHT){fprintf(stderr,"Clipped UI text scene=%u char=%c pixel=%d,%d\n",ui_scene,ch,px,py);abort();}
   if(ui_ink[py*WIDTH+px]){fprintf(stderr,"Overlapping UI text scene=%u char=%c pixel=%d,%d\n",ui_scene,ch,px,py);abort();}
   ui_ink[py*WIDTH+px]=1;
  }
  x+=spacing;
 }
 abort();
}
static void give_ball(cu_state_cpu_t*c){
 unsigned owner=ENG_ADDR+PEOPLE+4*PERSON_SIZE;
 for(unsigned i=0;i<11;i++){
  unsigned p=ENG_ADDR+PEOPLE+i*PERSON_SIZE;
  putword(c,p+PERSON_X,40);putword(c,p+PERSON_Y,40);c->sram[p+PERSON_STATE]=0;c->sram[p+CHARGE]=0;
 }
 const unsigned xs[5]={128,192,128,64,128},ys[5]={96,160,224,160,160};
 for(unsigned i=0;i<5;i++){unsigned p=ENG_ADDR+PEOPLE+i*PERSON_SIZE;putword(c,p+PERSON_X,xs[i]);putword(c,p+PERSON_Y,ys[i]);}
 c->sram[owner+DIRECTION]=2;
 putword(c,ENG_ADDR+TEAMS+SELECTED,owner);
 putword(c,ENG_ADDR+BALL+OWNER,owner);putword(c,ENG_ADDR+BALL+LAST_OWNER,owner);
 putword(c,ENG_ADDR+BALL,128);putword(c,ENG_ADDR+BALL+2,160);putword(c,ENG_ADDR+BALL+4,0);
 putword(c,ENG_ADDR+BALL+6,128*16);putword(c,ENG_ADDR+BALL+8,160*16);putword(c,ENG_ADDR+BALL+10,0);
 putword(c,ENG_ADDR+MATCH+MATCH_STATE,1);putword(c,ENG_ADDR+MATCH+TIME_STATE,100);
 putword(c,ENG_ADDR+RENDERER+MESSAGE_COUNT,0);
 c->sram[ENG_ADDR+SETTINGS+2]=3;
}
static boole feature_hook(auint pc){
 cu_state_cpu_t*c=cu_avr_get_state();unsigned tick=word(c,ENG_ADDR+FRAMECOUNT);
 if(kind==4){
  if(pc==UPDATE_PC)layout_scene(c);
  if(pc==ENGINE_DRAW_PC){
   memset(ui_ink,0,sizeof ui_ink);
   if(ui_scene>=4)putword(c,PLATFORM+MODE,4); /* Draw the local-seat marker. */
  }
  if(pc==TEXT_PC)audit_text(c);
  if(pc==DISPLAY_PC){
   putword(c,PLATFORM+MODE,0);ui_frames++;
   if(ui_scene==0)snapshot("title-safe.ppm");
   if(ui_scene==1)snapshot("network-menu-safe.ppm");
   if(ui_scene==2)snapshot("options-safe.ppm");
   if(ui_scene==5)snapshot("lobby-safe.ppm");
   if(ui_scene==30)snapshot("results-safe.ppm");
   if(ui_scene==53)snapshot("results-three-digits-safe.ppm");
   if(ui_scene==103)snapshot("records-safe.ppm");
   if(ui_scene==101)snapshot("statistics-safe.ppm");
  }
 }
 if(kind==1 && pc==UPDATE_PC && c->sram[ENG_ADDR+GAMESTATE]==1){
  if(tick==100||tick==120||tick==140||tick==160||tick==180)give_ball(c);
 }
 if(kind==2 && pc==UPDATE_PC && c->sram[ENG_ADDR+GAMESTATE]==1 && tick==100){
  putword(c,ENG_ADDR+MATCH+MATCH_STATE,9);putword(c,ENG_ADDR+MATCH+TIME_STATE,151);
  c->sram[ENG_ADDR+TEAMS+SCORE]=2;c->sram[ENG_ADDR+TEAMS+TEAM_SIZE+SCORE]=1;
  memcpy(c->sram+ENG_ADDR+MATCH,"2-1",4);
 }
 observe(pc);
 if(kind==1 && pc==COMPLETE_PC){
  tick=word(c,ENG_ADDR+FRAMECOUNT);
  if(tick>=101&&tick<=161&&(tick-101)%20==0){
   unsigned icon=(tick-101)/20;int vx=(int16_t)word(c,ENG_ADDR+BALL+VX),vy=(int16_t)word(c,ENG_ADDR+BALL+VY);
   const int xs[4]={0,64,0,-64},ys[4]={-64,0,64,0};
   if((xs[icon] && (vx*xs[icon]<=0||abs(vx)<30||abs(vy)>20)) ||
      (ys[icon] && (vy*ys[icon]<=0||abs(vy)<30||abs(vx)>20)) || word(c,ENG_ADDR+BALL+OWNER)){
      fprintf(stderr,"Icon %u wrong pass %d,%d owner=%u\n",icon,vx,vy,word(c,ENG_ADDR+BALL+OWNER));failed=1;}
   passes_checked|=1u<<icon;
  }
  if(tick==195){held_checked=word(c,ENG_ADDR+BALL+OWNER)!=0;}
  if(tick==196){
   int vx=(int16_t)word(c,ENG_ADDR+BALL+VX),vy=(int16_t)word(c,ENG_ADDR+BALL+VY),vz=(int16_t)word(c,ENG_ADDR+BALL+VZ);
   charged_checked=vx==70&&vy==0&&vz==11&&!word(c,ENG_ADDR+BALL+OWNER);
   if(!charged_checked)fprintf(stderr,"Charge wrong %d,%d,%d\n",vx,vy,vz);
  }
 }
 return FALSE;
}
int main(int argc,char**argv){
 if(argc!=3)return 2;kind=!strcmp(argv[2],"icons")?1:!strcmp(argv[2],"rematch")?2:!strcmp(argv[2],"layout")?4:!strcmp(argv[2],"records")?5:3;
 if(!load_hex(argv[1]))return 2;memset(&headless_esp,0,sizeof headless_esp);memset(cu_avr_get_state()->eepr,255,2048);
 cu_avr_autofuse(FALSE);cu_ctr_reset();cu_avr_reset();cu_avr_set_execution_hook(feature_hook);
 if(kind==5){ // A save from build 2: HARD, five innings, blended radar, nothing after the settings.
  uint8_t*e=cu_avr_get_state()->eepr+64;memset(e,0,32);e[0]=e[1]=0x42;const uint8_t d[]={66,1,0x39,0,0,2};memcpy(e+2,d,6);for(int i=0;i<6;i++)e[8]^=d[i];
  memcpy(old_block,e,32);
 }
 unsigned saw_results=0,saw_lobby=0,games=0;
 for(unsigned f=0;f<1600;f++){
  cu_state_cpu_t*c=cu_avr_get_state();unsigned state=c->sram[ENG_ADDR+GAMESTATE],tick=word(c,ENG_ADDR+FRAMECOUNT);auint buttons=0;unsigned rows;uint32_t cycles;
  if(kind==4){
   ui_scene=f<60?0:(f-60)/6;
   if(ui_scene>=104){assert(ui_texts>500 && ui_frames>100 && stats_texts>=480);puts("PASS UI: baseball statistics including runs and three-digit counters; title/network/options/records/pause/lobbies and all 16 team-name pairs, 1/2/3-digit scores; every ink pixel inside 8px margins with no text overlap");return 0;}
  }else if(kind==5){
   uint8_t*e=c->eepr+64;
   if(f==50)for(int i=0;i<5;i++)old_settings[i]=c->sram[ENG_ADDR+SETTINGS+i];
   if(state==0&&f>=60&&f%30<6)buttons=games<3?CU_CTR_SNES_M_B:0;
   if(state==2&&!(c->sram[ENG_ADDR+READY]&1)&&f%30<6)buttons=CU_CTR_SNES_M_B;
   if(state==1&&tick==20){ // End each game at once: a win, a tie after 18, a loss without a better home run.
    c->sram[BASEBALL+BB_PHASE]=3;c->sram[BASEBALL+BB_HALF]=35;c->sram[BASEBALL+BB_OUTS]=3;putword(c,BASEBALL+BB_TICKS,60);
    c->sram[ENG_ADDR+TEAMS+SCORE]=games==0?3:2;c->sram[ENG_ADDR+TEAMS+TEAM_SIZE+SCORE]=games==2?4:2;putword(c,BASEBALL+BB_LONGEST,games==0?412:games==1?455:401);
   }
   if(state==3&&!saw_results){saw_results=f;games++;}
   if(state==3&&saw_results&&f>saw_results+20){if(games==3){
     const uint8_t want[]={0,0,1,1,455&255,455>>8};uint8_t check=0x5a;for(int i=0;i<6;i++)check^=want[i];
     assert(!memcmp(e,old_block,10));assert(!memcmp(e+10,want,6));assert(e[16]==check);assert(old_settings[0]==1 && old_settings[1]==1);
     for(int i=17;i<32;i++)assert(!e[i]);for(int i=0;i<2048;i++)assert((i>=64&&i<96)||c->eepr[i]==255);
     puts("PASS records: a build 2 save keeps its settings and block; win, tie, loss and longest home run stored");return 0;
    }
    if(f%30<6)buttons=CU_CTR_SNES_M_B;
   }
   if(state!=3)saw_results=0;
  }else if(kind==3){
   if((f>=60&&f<66)||(f>=80&&f<86)||(f>=100&&f<106))buttons=CU_CTR_SNES_M_DOWN;
   if(f>=120&&f<126)buttons=CU_CTR_SNES_M_B;
   for(unsigned row=0;row<7;row++){
    unsigned at=140+row*40;
    if(f>=at&&f<at+6)buttons=CU_CTR_SNES_M_B;
    if(f>=at+20&&f<at+26)buttons=CU_CTR_SNES_M_DOWN;
   }
   if(f>=410&&f<416)buttons=CU_CTR_SNES_M_B;
   if(f>=430&&f<436)buttons=CU_CTR_SNES_M_DOWN;
   if(f>=450&&f<456)buttons=CU_CTR_SNES_M_B;
   if(f==440)snapshot("options.ppm");
   if(f==500){cu_avr_reset();cu_avr_set_execution_hook(feature_hook);}
   if(f==560){
    const uint8_t expected[5]={1,0,0,1,2};
    if(memcmp(c->sram+ENG_ADDR+SETTINGS,expected,5)||!(c->sram[PLATFORM+16]&1)||c->sram[PLATFORM+RADAR_STYLE]){fprintf(stderr,"Saved settings not restored\n");return 4;}
    puts("PASS options: controller edits, EEPROM save, reset and restore");return 0;
   }
  }else{
   if(f>=60&&f<66)buttons=CU_CTR_SNES_M_B;
   if(kind==1&&state==1){
    if(tick<170){
     buttons=CU_CTR_SNES_M_LSH;
     const auint icons[4]={CU_CTR_SNES_M_A,CU_CTR_SNES_M_B,CU_CTR_SNES_M_X,CU_CTR_SNES_M_Y};
     for(unsigned i=0;i<4;i++)if(tick>=100+i*20&&tick<102+i*20)buttons|=icons[i];
    }else if(tick>=180&&tick<195)buttons=CU_CTR_SNES_M_B;
    if(tick==99)snapshot("icon-targets.ppm");
    if(tick>=198){if(failed||passes_checked!=15||!held_checked||!charged_checked||bad_r1||bad_tearing||bad_transpose||oracle_errors)return 5;puts("PASS controls: L+A/B/X/Y select exact teammates; charged B holds possession and shoots on release");return 0;}
   }
   if(kind==2){
    if(state==3){saw_results=1;snapshot("results.ppm");buttons=f%30<6?CU_CTR_SNES_M_B:0;}
    if(state==2){saw_lobby=1;buttons=!(c->sram[ENG_ADDR+READY]&1)&&f%30<6?CU_CTR_SNES_M_B:0;}
    if(saw_lobby&&state==1){
     if(!saw_results||c->sram[ENG_ADDR+TEAMS+SCORE]||c->sram[ENG_ADDR+TEAMS+TEAM_SIZE+SCORE])return 6;
     puts("PASS results: final score, rematch vote, ready countdown and clean kickoff");return 0;
    }
   }
  }
  cu_ctr_setsnes(0,buttons);run_frame(&rows,&cycles);
  if(f>60 && !(kind==3&&f>=500&&f<560) && (rows!=262||cycles!=476840)){fprintf(stderr,"Video timing f=%u rows=%u cycles=%u\n",f,rows,cycles);return 7;}
 }
 return 8;
}
