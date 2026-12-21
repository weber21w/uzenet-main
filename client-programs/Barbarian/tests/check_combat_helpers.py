"""Exhaustive clash-counter and bounded score equivalence for flash compaction."""
from pathlib import Path
import subprocess,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'))
ns={'__file__':str(R/'tests/check_logic.py')};exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
code=r'''
#include <assert.h>
static void OldClash(BarbarianState *g){
 g->choixCLING++;
 if(g->choixCLING>3)g->choixCLING=1;
 if(g->choixCLING==1)BarbarianMixPlayChannel(3,BARB_SFX_BLOCK1,0);
 if(g->choixCLING==2)BarbarianMixPlayChannel(3,BARB_SFX_BLOCK2,0);
 if(g->choixCLING==3)BarbarianMixPlayChannel(3,BARB_SFX_BLOCK3,0);
}
static void OldGrunt(BarbarianState *g){
 g->songrogne++;if(g->songrogne>6)g->songrogne=0;
 if(g->songrogne==3)BarbarianMixPlayChannel(3,BARB_SFX_PAIN1,0);
 if(g->songrogne==6)BarbarianMixPlayChannel(3,BARB_SFX_PAIN2,0);
}
static void OldAward(BarbarianState *g,u8 victim,u8 reaction){
 static const u8 awards[]={125,100,100,100,125,200,125,125};
 u8 move=victim?g->joueurA:g->joueurB,index=(u8)(move-46)/2;
 u16 points=reaction==1?5000:index<8?awards[index]:100;
 if(reaction==2&&(move==32||move==34))points=0;
 if(victim)g->scoreA+=points;else g->scoreB+=points;
}
int main(void){
 unsigned count=0;
 for(int n=0;n<256;n++){
  BarbarianState a,b;memset(&a,0x55,sizeof a);a.choixCLING=(s8)n;b=a;
  event_count=0;OldClash(&a);unsigned old_count=event_count;Sound old[128];memcpy(old,events,sizeof old);
  event_count=0;BarbarianClashSound(&b);
  assert(event_count==old_count&&memcmp(old,events,event_count*sizeof(Sound))==0);
  assert(memcmp(&a,&b,sizeof a)==0);count++;
 }
 for(int n=0;n<256;n++){
  BarbarianState a,b;memset(&a,0x55,sizeof a);a.songrogne=(s8)n;b=a;
  event_count=0;OldGrunt(&a);unsigned old_count=event_count;Sound old[128];memcpy(old,events,sizeof old);
  event_count=0;BarbarianGruntSound(&b);
  assert(event_count==old_count&&memcmp(old,events,event_count*sizeof(Sound))==0);
  assert(memcmp(&a,&b,sizeof a)==0);count++;
 }
 const s32 scores[]={0,12345,0x7fff0000,-4000};
 for(int v=0;v<2;v++)for(int reaction=0;reaction<3;reaction++)for(int move=0;move<256;move++)for(int n=0;n<4;n++){
  BarbarianState a,b;memset(&a,0x55,sizeof a);a.scoreA=scores[n];a.scoreB=scores[3-n];
  if(v)a.joueurA=(s8)move;else a.joueurB=(s8)move;b=a;
  OldAward(&a,v,reaction);BarbarianAwardHit(&b,v,reaction);
  assert(memcmp(&a,&b,sizeof a)==0);count++;
 }
 printf("PASS: %u exhaustive clash and score cases; state writes and ordered sound match\n",count);
}
'''
O=R/'build/amiga-guard-overhead';O.mkdir(exist_ok=True);(O/'helpers.c').write_text(ns['prefix']+code)
subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(O/'helpers.c'),'-o',str(O/'helpers')],check=True)
subprocess.run([str(O/'helpers')],check=True)
