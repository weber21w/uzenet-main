"""Standing geometry during jump landing/completion/cancel, with low-hit controls."""
from pathlib import Path
import subprocess,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'));ns={'__file__':str(R/'tests/check_logic.py')}
exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
code=r'''
#include <assert.h>
static void init(BarbarianState *g,int b,int m,int age,int repeat,int ref){
 memset(g,0,sizeof *g);g->partie=2;g->jeu=1;g->sens=m?9:6;
 int right=b==m,other=right?24:16;g->xA=b?other:20;g->xB=b?20:other;
 g->vieA=g->vieB=12;g->yFA=g->yFB=15;g->yTA=g->yTB=16;g->yMA=g->yMB=18;g->yGA=g->yGB=18;
 BarbarianBodyX(g,0,m?0:15);BarbarianBodyX(g,1,m?15:0);
 g->reftemps=g->reftempsB=ref;g->temps=(s16)((u16)ref+age);g->levier1=g->levier2=repeat?5:8;
 g->joueurA=b?m:24+m;g->joueurB=b?24+m:m;g->Aoccupe=g->Boccupe=1;
 if(b)g->spriteavanceB=repeat?5:0;else g->spriteavanceA=repeat?5:0;
 g->GOTOU=b?24:26;event_count=0;
}
int main(void){unsigned n=0;
 for(int b=0;b<2;b++)for(int m=0;m<2;m++)for(int mode=0;mode<4;mode++)for(int wrap=0;wrap<2;wrap++){
  const int ages[]={21,27,28,1};int age=ages[mode];BarbarianState g;init(&g,b,m,age,mode==3,wrap?32750:100);
  if(b)AfterB(&g);else AfterA(&g);
  int body=20+(b==m?4:0);
  assert((b?g.spriteB:g.spriteA)==0);assert((b?g.yGB:g.yGA)==20);assert((b?g.decapiteB:g.decapiteA)==1);
  assert((b?g.xMB:g.xMA)==body&&(b?g.xGB:g.xGA)==body);n++;
  /* The existing kick contact must see the same low target as standing. */
  /* Geometry was checked across wrap; isolate the existing kick timer. */
  s16 t=121;g.temps=t;g.levier1=g.levier2=5;
  if(b){
   g.joueurA=54+m;g.Aoccupe=1;g.reftemps=(s16)((u16)t-7);g.GOTOU=26;
   AfterA(&g);AfterB(&g);
  }else{
   g.joueurB=54+m;g.yAttB=20;g.xAttB=g.xB+(m?7:-3);g.GOTOU=0;AfterPre(&g);AfterA(&g);
  }
  if((b?g.vieB:g.vieA)!=11||(b?g.scoreA:g.scoreB)!=125){fprintf(stderr,"b%d m%d mode%d wrap%d hp%d score%d\n",b,m,mode,wrap,b?g.vieB:g.vieA,b?g.scoreA:g.scoreB);return 1;}
  n++;
 }
 printf("PASS: %u landing/finish/cancel geometry and low-hit cases, both actors/facings and clock wrap\n",n);
}
'''
O=R/'build/amiga-landing-fix';(O/'landing.c').write_text(ns['prefix']+'\n'.join(ns['wrappers'])+code)
subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(O/'landing.c'),'-o',str(O/'landing')],check=True)
subprocess.run([str(O/'landing')],check=True)
