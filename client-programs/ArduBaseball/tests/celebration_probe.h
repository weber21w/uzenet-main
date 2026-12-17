/* Host-only integration probe. Inject the same own-goal celebration at a
 * confirmed tick, then drive fresh, staggered controller votes through the
 * actual cable/Uzenet transport. No deployed ROM code is patched. */
static unsigned goal_probe_enabled,goal_probe_started,goal_probe_done;
static unsigned goal_probe_mask,goal_probe_hud,goal_probe_start;
static uint32_t goal_probe_clock;
static uint32_t goal_clock(cu_state_cpu_t*c){
 unsigned at=ENG_ADDR+MATCH+MATCH_TIMER;
 return word(c,at)|((uint32_t)word(c,at+2)<<16);
}
static void goal_require(cu_state_cpu_t*c,int okay,const char*message){
 if(!okay){
  fprintf(stderr,"Celebration probe: %s tick=%u state=%u votes=%x ready=%x\n",message,
   word(c,ENG_ADDR+FRAMECOUNT),word(c,ENG_ADDR+MATCH+MATCH_STATE),goal_probe_mask,c->sram[ENG_ADDR+READY]);
  exit(21);
 }
}
static void goal_probe(cu_state_cpu_t*c,unsigned pc){
 if(!goal_probe_enabled)return;
 if(pc==UPDATE_PC && c->sram[ENG_ADDR+GAMESTATE]==1){
  unsigned tick=word(c,ENG_ADDR+FRAMECOUNT),match=ENG_ADDR+MATCH;
  if(!goal_probe_started && tick==80){
   unsigned b=ENG_ADDR+BALL;
   putword(c,match+MATCH_STATE,7);memset(c->sram+match+TIME_STATE,0,4);
   putword(c,match+ELECTED_TEAM,ENG_ADDR+TEAMS);putword(c,match+ELECTED_KICKER,0);
   putword(c,b+OWNER,0);putword(c,b+LAST_OWNER,ENG_ADDR+PEOPLE+8*PERSON_SIZE);
   putword(c,b,128);putword(c,b+2,160);putword(c,b+4,0);
   putword(c,b+6,128*16);putword(c,b+8,160*16);putword(c,b+10,0);
   putword(c,b+VX,0);putword(c,b+VY,0);putword(c,b+VZ,0);c->sram[b+BACKSPIN]=0;
   c->sram[ENG_ADDR+READY]=0;c->sram[ENG_ADDR+TEAMS+SCORE]=1;c->sram[ENG_ADDR+TEAMS+TEAM_SIZE+SCORE]=0;
   memcpy(c->sram+match,"1-0",4);putword(c,ENG_ADDR+RENDERER+MESSAGE_COUNT,0);
   goal_probe_started=1;goal_probe_start=tick;goal_probe_clock=goal_clock(c);
  }
  if(goal_probe_started && !goal_probe_done){
   unsigned state=word(c,match+MATCH_STATE),players=c->sram[ENG_ADDR+SESSION_PLAYERS];
   goal_require(c,goal_clock(c)==goal_probe_clock,"clock advanced during celebration");
   if(state==7){
    for(unsigned i=0;i<players;i++){
     unsigned input=word(c,PLATFORM+INPUTS+i*2),previous=word(c,PLATFORM+INPUTS-8+i*2);
     if((input&~previous)&0x20)goal_probe_mask|=1u<<i;
    }
    goal_require(c,tick-goal_probe_start<150,"unanimous votes did not skip");
   }else{
    goal_require(c,state==0,"unexpected transition");
    goal_require(c,goal_probe_mask==((1u<<players)-1),"skip without unanimous fresh input");
    goal_require(c,tick-goal_probe_start>=30 && tick-goal_probe_start<150,"skip outside allowed window");
    goal_require(c,!c->sram[ENG_ADDR+READY],"votes survived kickoff");
    goal_require(c,c->sram[ENG_ADDR+TEAMS+SCORE]==1 && !c->sram[ENG_ADDR+TEAMS+TEAM_SIZE+SCORE],"score changed during restart");
    goal_require(c,word(c,match+ELECTED_TEAM)==ENG_ADDR+TEAMS+TEAM_SIZE,"wrong conceding-side kickoff");
    goal_require(c,goal_probe_hud,"own-goal/vote HUD was never displayed");
    goal_probe_done=1;
    printf("GOAL SKIP confirmed humans=%u mask=%x tick=%u clock=frozen OG=shown\n",players,goal_probe_mask,tick);fflush(stdout);
   }
  }
 }
 if(pc==DISPLAY_PC && goal_probe_started && !goal_probe_done && word(c,ENG_ADDR+MATCH+MATCH_STATE)==7){
  unsigned votes=c->sram[ENG_ADDR+READY],count=0;while(votes){count+=votes&1;votes>>=1;}
  goal_require(c,c->sram[HUD+20]==27 && c->sram[HUD+21]==19,"missing OG tag");
  goal_require(c,c->sram[HUD+5]==14 && c->sram[HUD+6]==3+count && c->sram[HUD+7]==2 &&
   c->sram[HUD+8]==3+c->sram[ENG_ADDR+SESSION_PLAYERS],"wrong vote display");
  goal_probe_hud++;
 }
}
static unsigned goal_buttons(cu_state_cpu_t*c,unsigned buttons,unsigned seat){
 if(!goal_probe_enabled || !goal_probe_started || goal_probe_done)return buttons;
 unsigned tick=word(c,ENG_ADDR+FRAMECOUNT),begin=92+seat*8;
 return tick>=begin && tick<begin+4?CU_CTR_SNES_M_B:0;
}
static void goal_probe_finish(cu_state_cpu_t*c){
 if(goal_probe_enabled)goal_require(c,goal_probe_done,"shared celebration never completed");
}
