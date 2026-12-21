"""Independent original-disk phase/transition facts for noncombat handlers."""
from pathlib import Path
import json,subprocess,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'))
ns={'__file__':str(R/'tests/check_logic.py')}
exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
f=json.loads((R/'data/amiga-rom-gameplay.json').read_text())
code=r'''
#include <assert.h>
static unsigned count;
static void init(BarbarianState *g,int b,int m){
 memset(g,0,sizeof *g);g->xA=g->xB=20;g->sens=m?9:6;g->partie=2;
 if(b)g->xA=b==m?35:5;else g->xB=b==m?35:5;
 g->distance=15;g->yTA=g->yTB=16;g->yMA=g->yMB=18;g->yGA=g->yGB=20;
 g->vieA=g->vieB=12;g->xFA=g->xTA=g->xMA=g->xGA=g->xA+4;g->xFB=g->xTB=g->xMB=g->xGB=g->xB;
 g->reftemps=g->reftempsB=100;g->levier1=g->levier2=8;
}
static void pass(BarbarianState *g,int b,int t,int occupied){
 g->temps=t;g->GOTOU=occupied?(b?24:26):0;event_count=0;if(b)AfterB(g);else AfterA(g);
}
int main(void){
 const int jumpPose[]={JUMPPOSE};
 for(int b=0;b<2;b++)for(int m=0;m<2;m++){
  BarbarianState g;init(&g,b,m);
  s8 *state=b?&g.joueurB:&g.joueurA,*busy=b?&g.Boccupe:&g.Aoccupe,*pose=b?&g.spriteB:&g.spriteA;
  s8 *latch=b?&g.spriteavanceB:&g.spriteavanceA;
  *state=24+m;*busy=1;
  for(int t=0;t<=JDURATION;t++){
   pass(&g,b,100+t,1);
   if(t<JDURATION){assert(*state==24+m&&*busy==1&&*pose==jumpPose[t/7]);}
   else assert(*state==m&&!*busy&&*pose==0&&*latch==5);
   assert((b?g.xB:g.xA)==20);
   assert((b?g.yGB:g.yGA)==(t>=21?20:18));
   assert((b?g.decapiteB:g.decapiteA)==(t>=21));count++;
  }
  /* A first jump completes despite neutral input; a repeat can cancel. */
  for(int repeat=0;repeat<2;repeat++){
   init(&g,b,m);*state=24+m;*busy=1;*latch=repeat?5:0;
   g.levier1=g.levier2=5;pass(&g,b,101,1);
   assert(*state==(repeat?m:24+m));assert(*busy==!repeat);
   assert((b?g.yGB:g.yGA)==(repeat?20:18));
   assert((b?g.decapiteB:g.decapiteA)==repeat);count++;
  }
  /* The latch is canonical, clears on another reaction, and freezes when blocked. */
  init(&g,b,m);*state=69;*latch=5;s8 route=1;s16 ref=100;
  BarbarianHandleMove(&g,&route,101,&ref,b);assert(*latch==5);
  route=0;BarbarianHandleMove(&g,&route,101,&ref,b);assert(*latch==0&&*state==69);count+=2;
  /* Modular ages cross the port's signed clock boundary. */
  init(&g,b,m);*state=24+m;*busy=1;ref=32760;
  for(int t=0;t<=28;t++){
   route=0;BarbarianHandleJump(&g,&route,(s16)((u16)ref+t),&ref,b);
   assert(*pose==(t<28?jumpPose[t/7]:0));assert(*busy==(t<28));count++;
  }
  /* All entry/rise phases, independent actor clocks and protected exit. */
  for(int phase=0;phase<3;phase++)for(int guard=0;guard<2;guard++){
   if(guard&&phase!=2)continue;
   init(&g,b,m);*state=26+3*m+phase;*busy=phase!=1;
   s8 *gf=b?&g.protegeDB:&g.protegeDA;if(guard)*gf=2;
   if(b)g.reftemps=600;else g.reftempsB=600;
   for(int t=0;t<=7;t++){
    pass(&g,b,100+t,1);
    if(phase==1){assert(*pose==10&&!*busy);}
    else if(t<7){assert(*pose==(guard?17:9)&&*busy);}
    else assert(*pose==(phase==0?10:0)&&!*busy&&*state==(phase==0?27+3*m:m));
    if(guard&&t==7)assert(*gf==0);
    assert((b?g.yAttA:g.yAttB)==0);count++;
   }
  }
  for(int high=0;high<2;high++){
   init(&g,b,m);*state=(high?38:42)+2*m;*busy=1;int ticks=high?14:7;
   for(int t=0;t<=ticks;t++){
    pass(&g,b,100+t,1);int x=b?g.xB:g.xA;
    assert(x==20+(high?(b==m?-1:1)*(t>=7?2:1):0));
    assert(*pose==(high?(t<7?6:17):(t<7?17:18)));
    assert(*busy==(t<ticks));
    if(!high)assert((b?g.decapiteB:g.decapiteA)==(t<7));
    unsigned sounds=0;for(unsigned i=0;i<event_count;i++)sounds+=events[i].sample==BARB_SFX_GUARD;
    assert(sounds==(t==7));count++;
   }
  }
  /* Neutral middle-guard exit must be canonical/frozen, not a display trick. */
  init(&g,b,m);*state=43+2*m;*busy=0;g.levier1=g.levier2=5;
  if(b)g.protegeDB=1;else g.protegeDA=1;
  pass(&g,b,100,0);assert(*state==28+3*m&&*busy&&*pose==17);
  for(int t=1;t<=7;t++){pass(&g,b,100+t,1);assert(*pose==(t<7?17:0));count++;}
 }
 printf("PASS: %u noncombat states: both actors/facings, first/repeat jump, crouch/rise, guards, release\n",count);
}
'''.replace('JUMPPOSE',','.join(map(str,f['jump']['poses']))).replace('JDURATION',str(f['jump']['duration']))
out=R/'build/amiga-gameplay-fix';out.mkdir(exist_ok=True)
(out/'noncombat.c').write_text(ns['prefix']+'\n'.join(ns['wrappers'])+code)
subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(out/'noncombat.c'),'-o',str(out/'noncombat')],check=True)
subprocess.run([str(out/'noncombat')],check=True)
