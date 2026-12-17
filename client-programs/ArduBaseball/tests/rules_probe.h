/* Host-only shared contact scene. The actual shipped ROM assesses the foul;
 * every console receives the same scene and real confirmed controller input. */
static unsigned rules_started,rules_confirmed,rules_pause,rules_pause_checked;
static unsigned rules_paused_ticks;
static void rules_require(int okay,const char*message){if(!okay){fprintf(stderr,"Rules probe: %s\n",message);exit(23);}}
static void rules_probe(cu_state_cpu_t*c,unsigned pc){
 if(pc!=UPDATE_PC)return;
 unsigned state=c->sram[ENG_ADDR+GAMESTATE],tick=word(c,ENG_ADDR+FRAMECOUNT),m=ENG_ADDR+MATCH;
 if(!rules_started && state==1 && tick==70){
  rules_started=1;putword(c,m+MATCH_STATE,1);memset(c->sram+m+BOX,0,4);memset(c->sram+m+PENALTY_TICKS,0,8);
  c->sram[m+ICING]=c->sram[m+OFFSIDE]=0;
  for(unsigned i=0;i<10;i++){unsigned p=ENG_ADDR+PEOPLE+i*PERSON_SIZE;putword(c,p+PERSON_X,20);putword(c,p+PERSON_Y,50);c->sram[p+PERSON_STATE]=0;}
  unsigned p=ENG_ADDR+PEOPLE+3*PERSON_SIZE,v=ENG_ADDR+PEOPLE+8*PERSON_SIZE,b=ENG_ADDR+BALL;
  putword(c,p+PERSON_X,126);putword(c,p+PERSON_Y,180);c->sram[p+PERSON_STATE]=4;c->sram[p+DIRECTION]=2;c->sram[p+ANIMATION_FRAME]=0;
  putword(c,v+PERSON_X,129);putword(c,v+PERSON_Y,180);
  putword(c,b+OWNER,0);putword(c,b,180);putword(c,b+2,220);putword(c,b+4,0);
  putword(c,b+6,180*16);putword(c,b+8,220*16);putword(c,b+10,0);
  putword(c,b+VX,0);putword(c,b+VY,0);putword(c,b+VZ,0);
 }
 if(rules_started && !rules_confirmed && state==1 && tick==71){
  rules_require(c->sram[m+BOX]==4 && word(c,m+PENALTY_TICKS)==3600,"real contact did not assess minor");
  rules_require(c->sram[m+RULE]==3 && word(c,m+MATCH_STATE)==0,"missing penalty faceoff");
  rules_require(c->sram[HUD+20]==25 && c->sram[HUD+21]==26 && c->sram[HUD+10]==6,"missing minor/strength HUD");
  if(c->sram[HUD+14]==4)snapshot("minor-faceoff.ppm");
  rules_confirmed=1;puts("RULES confirmed minor=1 skaters=3/4 faceoff=defensive HUD=shown");fflush(stdout);
 }
 if(rules_confirmed && !rules_pause_checked){
  if(state==4){
   if(!rules_pause){rules_pause=1;rules_paused_ticks=word(c,m+PENALTY_TICKS);rules_require(rules_paused_ticks>0,"minor missing during pause");}
   rules_require(word(c,m+PENALTY_TICKS)==rules_paused_ticks,"penalty ran during shared pause");
  }else if(rules_pause && state==1){rules_pause_checked=1;puts("RULES penalty clock frozen during shared pause");}
 }
}
