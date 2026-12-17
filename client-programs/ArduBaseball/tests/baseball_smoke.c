#define RULES_TEST
#include "stats_smoke.c"
#define G BASEBALL
static unsigned item,step;
static void begin_baseball(cu_state_cpu_t*c){
 c->sram[ENG_ADDR+GAMESTATE]=4;memset(c->sram+PLATFORM+INPUTS-8,0,16);putword(c,PLATFORM+MODE,0);
 c->sram[ENG_ADDR+SESSION_PLAYERS]=4;c->sram[ENG_ADDR+TEAM_MASK]=10;c->sram[ENG_ADDR+SETTINGS]=0;c->sram[ENG_ADDR+SETTINGS+2]=3;
 c->sram[T(0)+CONTROLLER]=0;c->sram[T(1)+CONTROLLER]=1;c->sram[T(0)+COOPERATIVE]=c->sram[T(1)+COOPERATIVE]=1;
}
static void dispatch_baseball(cu_state_cpu_t*c){
 if(!step){begin_baseball(c);invoke(c,BB_RESET_PC,G);return;}
 if(item<6){
  if(item==4)c->sram[ENG_ADDR+SESSION_PLAYERS]=2;
  if(item==5)c->sram[T(1)+CONTROLLER]=2;
  invoke(c,BB_SEAT_PC,G);reg(c,22,item<4?item/2:item==4?0:1);reg(c,20,item<4?item%2:1);return;
 }
 if(item<=8){c->sram[G+BB_AIM]=8;c->sram[G+BB_WIND]=20;invoke(c,BB_PITCH_PC,G);reg(c,22,item-6);return;}
 if(item<=15){
  putword(c,G+BB_TICKS,item>=11&&item<=13?31:36);c->sram[G+BB_PITCH_LENGTH]=36;
  if(item==12||item==13)c->sram[G+BB_STRIKES]=2;if(item==15)c->sram[G+BB_BASES]=7;
  if(item==13)c->sram[G+BB_AIM]=242;
  invoke(c,BB_CONTACT_PC,G);reg(c,22,item==9?2:item==10||item==13?3:1);reg(c,20,item>=11&&item<=13?8:0);return;
 }
 if(item<=21){
  c->sram[G+BB_START_BASES]=item==19?7:item==20?5:7;c->sram[G+BB_BASES]=item==17?7:item==18?4:0;
  if(item==21){c->sram[G+BB_START_SCORE]=3;c->sram[T(0)+SCORE]=5;}
  invoke(c,BB_AWARD_PC,G);reg(c,22,item<=18?1:item==20?2:4);return;
 }
 if(item<=26){
  c->sram[G+BB_PHASE]=2;c->sram[G+BB_ACTIVE]=15;c->sram[G+BB_FORCED]=15;c->sram[G+BB_OUTS]=item<=24?2:0;c->sram[T(0)+SCORE]=1;
  for(unsigned n=0;n<4;n++)putword(c,G+BB_RUNNER+n*2,n*256+100);
  if(item==24)putword(c,G+BB_RUNNER,300);
  invoke(c,BB_OUT_PC,G);reg(c,22,item==23?3:item==25?1:0);reg(c,20,item==22||item>=25);return;
 }
 if(item<=31){
  unsigned n=item==27||item==28?0:item==31?3:1;c->sram[G+BB_PHASE]=2;c->sram[G+BB_ACTIVE]=1u<<n;
  c->sram[G+BB_FORCED]=item==27?1:item==30?2:0;
  putword(c,G+BB_RUNNER+n*2,item==27?250:item==28?256:item==31?1020:300);c->sram[G+BB_TARGET+n]=item==31?4:item==27?1:2;
  invoke(c,BB_RUNNERS_PC,G);reg(c,22,item==28?16:item==29||item==30?32:0);return;
 }
 if(item<=35){c->sram[G+BB_OUTS]=item==35?1:3;c->sram[G+BB_HALF]=item==33?4:item==34?5:0;c->sram[G+BB_BALLS]=3;c->sram[G+BB_STRIKES]=2;
  if(item==33)c->sram[T(1)+SCORE]=5;invoke(c,BB_NEXT_PC,G);return;}
 if(item==36){c->sram[G+BB_PHASE]=3;c->sram[G+BB_REPEAT]=1;c->sram[G+BB_STRIKES]=2;putword(c,G+BB_TICKS,60);invoke(c,BB_UPDATE_PC,G);return;}
 if(item==37){c->sram[G+BB_HALF]=5;c->sram[G+BB_START_BASES]=1;c->sram[G+BB_START_SCORE]=2;c->sram[T(0)+SCORE]=2;c->sram[T(1)+SCORE]=2;invoke(c,BB_AWARD_PC,G);reg(c,22,4);return;}
 if(item<=44){
  c->sram[G+BB_PHASE]=1;c->sram[G+BB_PITCH_LENGTH]=36;putword(c,G+BB_TICKS,item>=42?35:42);
  if(item==39||item==40)c->sram[G+BB_AIM]=13;
  if(item==38)c->sram[G+BB_STRIKES]=2;if(item==39){c->sram[G+BB_BALLS]=3;c->sram[G+BB_BASES]=7;}if(item==40)c->sram[G+BB_STRIKES]=2;
  if(item==42){c->sram[ENG_ADDR+SETTINGS+2]=1;putword(c,PLATFORM+INPUTS,128);}
  if(item>=43){c->sram[G+BB_ORDER]=1;putword(c,PLATFORM+INPUTS+(item==43?4:0),32);}
  invoke(c,BB_UPDATE_PC,G);return;
 }
 if(item==45){c->sram[T(0)+STATS]=255;invoke(c,BB_CONTACT_PC,G);reg(c,22,1);reg(c,20,0);putword(c,G+BB_TICKS,36);c->sram[G+BB_PITCH_LENGTH]=36;return;}
 if(item<=48){
  c->sram[G+BB_PHASE]=2;c->sram[G+BB_ACTIVE]=1;c->sram[G+BB_FORCED]=0;c->sram[G+BB_OWNER]=item==46?255:4;c->sram[G+BB_OUTS]=item==46?2:0;
  c->sram[ENG_ADDR+SETTINGS+2]=0;c->sram[G+BB_SELECTED]=item==46?0:4;putword(c,G+BB_TICKS,20);
  putword(c,G+BB_RUNNER,item==46?300:item==47?256:248);
  unsigned owner=item==46?0:4;putword(c,P(owner)+PERSON_X,item==46?128:176);putword(c,P(owner)+PERSON_Y,item==46?200:176);
  putword(c,B,item==46?128:176);putword(c,B+2,item==46?200:176);putword(c,B+4,item==46?3:0);putword(c,B+VZ,-16);
  if(item==46){c->sram[T(0)+SCORE]=1;putword(c,P(9)+PERSON_X,128);putword(c,P(9)+PERSON_Y,200);}
  invoke(c,BB_FIELD_PC,G);return;
 }
 if(item==49){c->sram[G+BB_OWNER]=0;putword(c,B,128);putword(c,B+2,188);invoke(c,BB_THROW_PC,G);reg(c,22,1);return;}
 if(item==50){c->sram[T(1)+CONTROLLER]=2;putword(c,G+BB_TICKS,59);invoke(c,BB_UPDATE_PC,G);return;}
 if(item==51||item==52){
  c->sram[ENG_ADDR+SESSION_PLAYERS]=2;c->sram[ENG_ADDR+TEAM_MASK]=2;c->sram[T(0)+COOPERATIVE]=c->sram[T(1)+COOPERATIVE]=0;
  c->sram[G+BB_PHASE]=2;c->sram[G+BB_SELECTED]=item==51?1:0;c->sram[G+BB_SELECTED+1]=1;c->sram[G+BB_OWNER]=item==51?1:255;
  c->sram[ENG_ADDR+SETTINGS+2]=0;putword(c,G+BB_TICKS,20);
  putword(c,B,102);putword(c,B+2,144);putword(c,B+4,item==52?20:0);
  putword(c,P(9)+PERSON_X,102);putword(c,P(9)+PERSON_Y,144); /* Where the ball will land. */
  putword(c,PLATFORM+INPUTS+2,item==51?16:512);invoke(c,BB_FIELD_PC,G);return;
 }
 if(item<=54){ // A trailing runner may not take, nor a lead runner reclaim, an occupied base.
  c->sram[G+BB_PHASE]=2;c->sram[G+BB_ACTIVE]=5;c->sram[G+BB_FORCED]=0;
  putword(c,G+BB_RUNNER,item==53?256:300);c->sram[G+BB_TARGET]=item==53?1:2;
  putword(c,G+BB_RUNNER+4,600);c->sram[G+BB_TARGET+2]=item==53?2:3;
  invoke(c,BB_RUNNERS_PC,G);reg(c,22,item==53?16:32);return;
 }
 if(item==55){ // A force out behind does not pull a runner off the base already reached.
  c->sram[G+BB_PHASE]=2;c->sram[G+BB_ACTIVE]=7;c->sram[G+BB_FORCED]=3;
  putword(c,G+BB_RUNNER,200);putword(c,G+BB_RUNNER+2,450);putword(c,G+BB_RUNNER+4,768);
  c->sram[G+BB_TARGET]=1;c->sram[G+BB_TARGET+1]=2;c->sram[G+BB_TARGET+2]=3;
  invoke(c,BB_OUT_PC,G);reg(c,22,0);reg(c,20,1);return;
 }
 if(item<=58){ // Low contact is a grounder, high contact a fly, the limit a foul tip.
  putword(c,G+BB_TICKS,36);c->sram[G+BB_PITCH_LENGTH]=36;c->sram[G+BB_AIM_Y]=(uint8_t)(item==56?5:item==57?-5:7);
  invoke(c,BB_CONTACT_PC,G);reg(c,22,1);reg(c,20,0);return;
 }
 if(item<=65){
  c->sram[G+BB_PHASE]=1;c->sram[G+BB_PITCH_LENGTH]=36;putword(c,G+BB_TICKS,item==60?42:item>=64?4:35);
  if(item==59){c->sram[G+BB_SWING]=1;c->sram[G+BB_SWING_TICK]=38;putword(c,PLATFORM+INPUTS,16);}
  if(item==60){c->sram[G+BB_SWING]=4;c->sram[G+BB_AIM]=13;}
  if(item==61)c->sram[G+BB_SWING]=3;
  if(item==62||item==63){c->sram[G+BB_SWING]=1;c->sram[G+BB_SWING_TICK]=36;}
  if(item==63){c->sram[G+BB_AIM]=5;c->sram[G+BB_BAT_X]=(uint8_t)-5;}
  if(item>=64){c->sram[G+BB_PITCH_KIND]=item==64;putword(c,PLATFORM+INPUTS+2,2);}
  invoke(c,BB_UPDATE_PC,G);return;
 }
 if(item==66){c->sram[G+BB_WIND]=30;invoke(c,BB_PITCH_PC,G);reg(c,22,0);return;}
 if(item<=68){c->sram[G+BB_WIND]=12;putword(c,G+BB_TICKS,50);if(item==68)putword(c,PLATFORM+INPUTS+2,32);invoke(c,BB_UPDATE_PC,G);return;}
 if(item==69){ // The close-up gives way to the field while the play stays live.
  c->sram[G+BB_PHASE]=2;c->sram[G+BB_ACTIVE]=1;c->sram[G+BB_TARGET]=1;c->sram[G+BB_OWNER]=255;putword(c,G+BB_TICKS,4);
  putword(c,B+6,128*16);putword(c,B+8,150*16);putword(c,B+VZ,40);invoke(c,BB_UPDATE_PC,G);return;
 }
 if(item==70){c->sram[G+BB_PHASE]=1;c->sram[G+BB_PITCH_LENGTH]=36;putword(c,G+BB_TICKS,42);c->sram[G+BB_AIM_Y]=13;invoke(c,BB_UPDATE_PC,G);return;}
 if(item==71){c->sram[G+BB_OUTS]=3;c->sram[G+BB_HALF]=35;invoke(c,BB_NEXT_PC,G);return;} // Still tied after 18.
 if(item<=79){ // Steals and pickoffs, as the white team's running partner and the red pitcher.
  c->sram[G+BB_BASES]=item==73?3:1;putword(c,G+BB_TICKS,20);
  if(item==72||item==73)putword(c,PLATFORM+INPUTS+4,64);
  if(item==74||item==75)putword(c,PLATFORM+INPUTS+2,16);
  if(item==74)putword(c,G+BB_RUNNER+2,280);
  if(item>=76){
   c->sram[G+BB_PHASE]=1;c->sram[G+BB_PITCH_LENGTH]=36;putword(c,G+BB_TICKS,42);putword(c,G+BB_RUNNER+2,400);
   if(item>=78)c->sram[G+BB_STRIKES]=2;
   if(item==79)c->sram[G+BB_OUTS]=2;
   if(item==77){c->sram[G+BB_BALLS]=3;c->sram[G+BB_AIM]=13;}
  }
  invoke(c,BB_UPDATE_PC,G);return;
 }
 if(item==80){c->sram[G+BB_PHASE]=3;c->sram[G+BB_REPEAT]=1;c->sram[G+BB_OUTS]=3;c->sram[G+BB_ORDER]=4;putword(c,G+BB_TICKS,60);invoke(c,BB_UPDATE_PC,G);return;}
 if(item<=85){ // Red pitcher: 81 tired, 82 spent and overthrown, 83 relieved, 84 no relievers left, 85 fresh arm stays.
  putword(c,G+BB_TICKS,50);c->sram[G+BB_TIRED+1]=item==82?60:item==85?0:45;c->sram[G+BB_RELIEF+1]=item==84;
  if(item<=82){c->sram[G+BB_WIND]=item==81?17:21;invoke(c,BB_UPDATE_PC,G);return;}
  putword(c,PLATFORM+INPUTS+2,512);invoke(c,BB_UPDATE_PC,G);return;
 }
 if(item<=87){ // The same late swing goes opposite ways for right- and left-handed batters.
  c->sram[G+BB_ORDER]=item==87;c->sram[G+BB_PITCH_LENGTH]=36;putword(c,G+BB_TICKS,38);invoke(c,BB_CONTACT_PC,G);reg(c,22,1);reg(c,20,0);return;
 }
 if(item<=90){ // Inside pitches: 88 hits the batter, 89 is the same pitch to a left-hander, 90 hits a left-hander.
  c->sram[G+BB_PHASE]=1;c->sram[G+BB_PITCH_LENGTH]=36;putword(c,G+BB_TICKS,42);c->sram[G+BB_BASES]=1;c->sram[G+BB_ORDER]=item!=88;c->sram[G+BB_AIM]=item==90?13:243;c->sram[G+BB_BEND]=item==90?3:253;
  invoke(c,BB_UPDATE_PC,G);return;
 }
 if(item<=92){ // 91 fumbles the ball, 92 may not touch it again yet.
  c->sram[G+BB_PHASE]=2;c->sram[G+BB_KIND]=1;c->sram[G+BB_ACTIVE]=1;c->sram[G+BB_TARGET]=1;c->sram[G+BB_OWNER]=255;c->sram[G+BB_GROUNDED]=item==92;c->sram[G+BB_BOBBLE]=item==92?9:0;
  putword(c,G+BB_TICKS,40);putword(c,G+BB_RNG,0);putword(c,B+VZ,-20);putword(c,B+VX,40);putword(c,B+6,128*16);putword(c,B+8,188*16);c->sram[B+0]=128;
  for(unsigned r=0;r<65536;r++){unsigned n=(uint16_t)(r*25173u+13849u);if(((n>>8)*100>>8)<2){putword(c,G+BB_RNG,r);break;}}
  invoke(c,BB_FIELD_PC,G);return;
 }
 complete=1;
}
static void check_baseball(cu_state_cpu_t*c){
 if(!step){step=1;return;}
 unsigned phase=c->sram[G+BB_PHASE],score=c->sram[T(0)+SCORE],bases=c->sram[G+BB_BASES];
 if(item<6)assert((c->iors[24]==(unsigned[]){0,2,1,3,255,255}[item]));
 else if(item<=8)assert((phase==1 && c->sram[G+BB_PITCH_LENGTH]==(unsigned[]){30,38,44}[item-6]));
 else if(item==9)assert(phase==2&&!c->sram[G+BB_GROUNDED]&&word(c,B+VZ)>=56&&word(c,B+VZ)<=64&&(int16_t)word(c,B+VY)<=-100&&(int16_t)word(c,B+VY)>=-132);
 else if(item==10)assert(phase==2 && (int16_t)word(c,B+VY)==-30&&c->sram[G+BB_GROUNDED]);
 else if(item==11||item==12)assert(phase==3 && c->sram[G+BB_REPEAT] && c->sram[G+BB_STRIKES]==(item==11?1:2));
 else if(item==13)assert(phase==3 && !c->sram[G+BB_REPEAT] && c->sram[G+BB_OUTS]==1);
 else if(item==14)assert(c->sram[G+BB_ACTIVE]==1 && c->sram[G+BB_FORCED]==1);
 else if(item==15)assert(c->sram[G+BB_ACTIVE]==15 && c->sram[G+BB_FORCED]==15);
 else if(item<=18)assert(bases==(item==16?1:item==17?7:5) && score==(item==17));
 else if(item==19)assert(score==4&&!bases);
 else if(item==20)assert(score==1 && bases==6);
 else if(item==21)assert(score==7);
 else if(item<=24)assert(c->sram[G+BB_OUTS]==3 && score==(item!=22));
 else if(item==25)assert(c->sram[G+BB_ACTIVE]==13 && c->sram[G+BB_FORCED]==1);
 else if(item==26)assert(c->sram[G+BB_ACTIVE]==14 && !c->sram[G+BB_FORCED]);
 else if(item==27)assert(word(c,G+BB_RUNNER)==256 && !c->sram[G+BB_FORCED] && c->sram[T(0)+STATS+1]==1);
 else if(item==28)assert(word(c,G+BB_RUNNER)==262 && c->sram[G+BB_TARGET]==2);
 else if(item==29)assert(word(c,G+BB_RUNNER+2)==294 && c->sram[G+BB_TARGET+1]==1);
 else if(item==30)assert(word(c,G+BB_RUNNER+2)==306 && c->sram[G+BB_TARGET+1]==2);
 else if(item==31)assert(score==1 && !c->sram[G+BB_ACTIVE]);
 else if(item==32)assert(c->sram[G+BB_HALF]==1 && !c->sram[G+BB_OUTS]);
 else if(item==34)assert(c->sram[G+BB_HALF]==6 && c->sram[G+BB_BASES]==2 && !phase);
 else if(item==33||item==37)assert(c->sram[ENG_ADDR+GAMESTATE]==3 && phase==4);
 else if(item==35)assert(!c->sram[G+BB_BALLS]&&!c->sram[G+BB_STRIKES]&&c->sram[G+BB_ORDER]==1);
 else if(item==36)assert(phase==0 && c->sram[G+BB_STRIKES]==2 && !c->sram[G+BB_ORDER]);
 else if(item==38)assert(phase==3 && c->sram[G+BB_OUTS]==1 && c->sram[T(0)+STATS+3]==1);
 else if(item==39)assert(score==1 && bases==7 && c->sram[T(0)+STATS+2]==1);
 else if(item==40)assert(c->sram[G+BB_BALLS]==1 && c->sram[G+BB_STRIKES]==2);
 else if(item==41)assert(c->sram[G+BB_STRIKES]==1 && phase==0);
 else if(item==42)assert(phase==1 && c->sram[G+BB_SWING]==1 && c->sram[G+BB_SWING_TICK]==39);
 else if(item==43)assert(phase==1 && c->sram[G+BB_SWING]==1);
 else if(item==44)assert(phase==1 && !c->sram[G+BB_SWING]);
 else if(item==45)assert(c->sram[T(0)+STATS]==255);
 else if(item==46)assert(phase==3 && score==0 && c->sram[G+BB_OUTS]==3);
 else if(item==47)assert(!c->sram[G+BB_OUTS]);
 else if(item==48)assert(c->sram[G+BB_OUTS]==1);
 else if(item==49)assert(c->sram[G+BB_OWNER]==255 && c->sram[G+BB_THROW]==1 && (int16_t)word(c,B+VX)>0);
 else if(item==50)assert(!phase && c->sram[G+BB_WIND]==1);
 if(item==51)assert(c->sram[G+BB_THROW]==1 && c->sram[G+BB_OWNER]==255);
 if(item==52)assert(c->sram[G+BB_SELECTED]==1);
 if(item==53)assert(c->sram[G+BB_TARGET]==1 && word(c,G+BB_RUNNER)==256);
 if(item==54)assert(c->sram[G+BB_TARGET+2]==3 && word(c,G+BB_RUNNER+4)==606);
 if(item==55)assert(c->sram[G+BB_TARGET+1]==1 && c->sram[G+BB_TARGET+2]==3);
 if(item==56)assert(phase==2 && c->sram[G+BB_GROUNDED]);
 if(item==57)assert(phase==2 && !c->sram[G+BB_GROUNDED] && word(c,B+VZ)>=40);
 if(item==58)assert(phase==3 && c->sram[G+BB_REPEAT] && c->sram[G+BB_STRIKES]==1);
 if(item==59)assert(phase==1 && c->sram[G+BB_SWING]==4);
 if(item==60||item==70)assert(!phase && c->sram[G+BB_BALLS]==1 && !c->sram[G+BB_STRIKES]);
 if(item==61)assert(phase==2 && c->sram[G+BB_KIND]==3);
 if(item==62)assert(phase==2 && c->sram[G+BB_KIND]==1 && c->sram[G+BB_CLOSE]);
 if(item==63)assert(phase==1 && c->sram[G+BB_SWING]==1);
 if(item==64||item==65)assert(c->sram[G+BB_BEND]==(item==64));
 if(item==66)assert(phase==1 && c->sram[G+BB_PITCH_LENGTH]==32 && abs((int8_t)c->sram[G+BB_AIM])<=8 && abs((int8_t)c->sram[G+BB_AIM_Y])<=8);
 if(item==67)assert(phase==1 && c->sram[G+BB_PITCH_LENGTH]==35);
 if(item==68)assert(!phase && c->sram[G+BB_WIND]==13);
 if(item==69)assert(phase==2 && !c->sram[G+BB_CLOSE]);
 if(item==71)assert(phase==4 && c->sram[ENG_ADDR+GAMESTATE]==3);
 if(item==72)assert(!phase && word(c,G+BB_RUNNER+2)==259);
 if(item==73)assert(!phase && word(c,G+BB_RUNNER+2)==259 && word(c,G+BB_RUNNER+4)==515);
 if(item==74)assert(phase==2 && c->sram[G+BB_THROW]==2 && c->sram[G+BB_REPEAT] && c->sram[G+BB_ACTIVE]==2 && c->sram[G+BB_TARGET+1]==2 && !c->sram[G+BB_CLOSE]);
 if(item==75)assert(!phase && !c->sram[G+BB_WIND]);
 if(item==76)assert(phase==2 && c->sram[G+BB_OWNER]==8 && c->sram[G+BB_STRIKES]==1 && c->sram[G+BB_REPEAT]);
 if(item==77)assert(phase==3 && bases==3 && c->sram[T(0)+STATS+2]==1);
 if(item==78)assert(phase==2 && c->sram[G+BB_OUTS]==1 && !c->sram[G+BB_REPEAT]);
 if(item==79)assert(phase==3 && c->sram[G+BB_OUTS]==3);
 if(item==80)assert(c->sram[G+BB_HALF]==1 && c->sram[G+BB_ORDER]==4 && !c->sram[G+BB_REPEAT]);
 if(item==81)assert(phase==1 && c->sram[G+BB_PITCH_LENGTH]==34 && c->sram[G+BB_TIRED+1]==47 && !c->sram[G+BB_TIRED]);
 if(item==82)assert(phase==1 && c->sram[G+BB_PITCH_LENGTH]==36 && c->sram[G+BB_TIRED+1]==62);
 if(item==83)assert(!phase && !c->sram[G+BB_TIRED+1] && c->sram[G+BB_RELIEF+1]==1 && !word(c,G+BB_TICKS));
 if(item==84)assert(c->sram[G+BB_TIRED+1]==45 && c->sram[G+BB_RELIEF+1]==1);
 if(item==85)assert(!c->sram[G+BB_RELIEF+1]);
 if(item==86||item==87)assert(phase==2 && (int16_t)word(c,B+VX)==(item==86?40:-40));
 if(item==88||item==90)assert(phase==3 && bases==3 && !c->sram[T(0)+STATS+2] && !c->sram[G+BB_REPEAT]);
 if(item==89)assert(!phase && bases==1 && c->sram[G+BB_BALLS]==1);
 if(item==91)assert(phase==2 && c->sram[G+BB_OWNER]==255 && c->sram[G+BB_BOBBLE]==18 && c->sram[G+BB_GROUNDED] && !c->sram[G+BB_OUTS] && (int16_t)word(c,B+VX)==-10);
 if(item==92)assert(c->sram[G+BB_OWNER]==255 && c->sram[G+BB_BOBBLE]==8);
 item++;step=0;
}
static boole baseball_hook(auint pc){
 cu_state_cpu_t*c=cu_avr_get_state();
 if(active&&pc==return_pc){check_baseball(c);memset(c->sram+PLATFORM+INPUTS-8,0,16);c->sram[ENG_ADDR+GAMESTATE]=4;memcpy(c->iors,registers,32);c->iors[CU_IO_SREG]=flags;active=0;}
 else if(!active&&!complete&&pc==UPDATE_PC&&c->sram[ENG_ADDR+GAMESTATE]!=0)dispatch_baseball(c);
 observe(pc);return FALSE;
}
int main(int argc,char**argv){
 assert(argc==2&&load_hex(argv[1]));memset(&headless_esp,0,sizeof headless_esp);memset(cu_avr_get_state()->eepr,255,2048);
 cu_avr_autofuse(FALSE);cu_ctr_reset();cu_avr_reset();cu_avr_set_execution_hook(baseball_hook);
 for(unsigned f=0;f<600;f++){cu_ctr_setsnes(0,f>=60&&f<66?CU_CTR_SNES_M_B:0);unsigned rows;uint32_t cycles;run_frame(&rows,&cycles);
  if(complete){assert(item==93&&!bad_r1&&!bad_transpose&&!oracle_errors);puts("PASS 93 native baseball scenarios: pitching, wind-up, curve steering, timing, height of contact, check swings, fouls/bunts, walks, home runs/doubles, force/tag/fly outs, runners, inning changes/walkoff/extra innings, steals/pickoffs, fatigue/relievers, left-handed batters, hit by pitch/errors, stats/reset and cooperative role ownership");return 0;}}
 fprintf(stderr,"Baseball fixture stalled: case=%u step=%u\n",item,step);return 1;
}
