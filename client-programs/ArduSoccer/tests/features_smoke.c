/* Deterministic test scenes run through the actual AVR control/game code. */
#define main base_fixture_main
#include "emulator_smoke.c"
#undef main
#include <assert.h>
static unsigned kind,passes_checked,charged_checked,held_checked,failed;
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
   if(abs(vx-xs[icon])>2||abs(vy-ys[icon])>2||word(c,ENG_ADDR+BALL+OWNER)){fprintf(stderr,"Icon %u wrong pass %d,%d owner=%u\n",icon,vx,vy,word(c,ENG_ADDR+BALL+OWNER));failed=1;}
   passes_checked|=1u<<icon;
  }
  if(tick==195){held_checked=word(c,ENG_ADDR+BALL+OWNER)!=0;}
  if(tick==196){
   int vx=(int16_t)word(c,ENG_ADDR+BALL+VX),vy=(int16_t)word(c,ENG_ADDR+BALL+VY),vz=(int16_t)word(c,ENG_ADDR+BALL+VZ);
   charged_checked=vx==70&&vy==0&&vz==82&&!word(c,ENG_ADDR+BALL+OWNER);
   if(!charged_checked)fprintf(stderr,"Charge wrong %d,%d,%d\n",vx,vy,vz);
  }
 }
 return FALSE;
}
int main(int argc,char**argv){
 if(argc!=3)return 2;kind=!strcmp(argv[2],"icons")?1:!strcmp(argv[2],"rematch")?2:3;
 if(!load_hex(argv[1]))return 2;memset(&headless_esp,0,sizeof headless_esp);memset(cu_avr_get_state()->eepr,255,2048);
 cu_avr_autofuse(FALSE);cu_ctr_reset();cu_avr_reset();cu_avr_set_execution_hook(feature_hook);
 unsigned saw_results=0,saw_lobby=0;
 for(unsigned f=0;f<1600;f++){
  cu_state_cpu_t*c=cu_avr_get_state();unsigned state=c->sram[ENG_ADDR+GAMESTATE],tick=word(c,ENG_ADDR+FRAMECOUNT);auint buttons=0;unsigned rows;uint32_t cycles;
  if(kind==3){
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
    const uint8_t expected[5]={3,0,2,1,2};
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
