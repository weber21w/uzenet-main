"""Attack-target roll rules against independent original reaction rows."""
from pathlib import Path
import hashlib,json,subprocess,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'));ns={'__file__':str(R/'tests/check_logic.py')};exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
f=json.loads((R/'data/amiga-attack-roll.json').read_text());assert hashlib.sha256((R/'build/amiga-roll-fix/original-roll-profiles.json').read_bytes()).hexdigest()==f['source_profiles_sha256']
profiles=json.loads((R/'build/amiga-roll-fix/original-roll-profiles.json').read_text())
rows=[]
for r in f['phases']:
 for pulse,raw in r['roll_reactions'].items():
  assert raw==[v['raw_reaction'] for v in profiles[pulse] if v['victim_selector']==r['original_selector']]
 allowed=[]
 for pulse in ['9','10','11']:
  gaps=sorted({d for row in r['roll_reactions'][pulse] for d in row[:4]})
  assert all(row[4]==26 for row in r['roll_reactions'][pulse])
  allowed.append(sum(1<<d for d in gaps))
 rows.append([r['state'],r['phase_tick'],r['port_picture'],*allowed])
code=r'''
#include <assert.h>
static const u8 cases[][6]={ROWS};
int main(void){unsigned count=0;
 for(unsigned t=0;t<sizeof cases/sizeof *cases;t++)for(int mode=0;mode<4;mode++)for(int m=0;m<2;m++)for(int pulse=0;pulse<3;pulse++)for(int gap=-1;gap<3;gap++)for(int sub=0;sub<7;sub+=6)for(int wrap=0;wrap<2;wrap++)for(int active=0;active<2;active++){
  int v=mode&1,right=v==m,x=20,ox=x+(right?gap:-gap);BarbarianState base={0};
  base.sens=m?9:6;base.xA=v?ox:x;base.xB=v?x:ox;
  base.joueurA=v?32+2*m:cases[t][0]+m;base.joueurB=v?cases[t][0]+m:32+2*m;
  base.spriteA=v?12+pulse:cases[t][2];base.spriteB=v?cases[t][2]:12+pulse;
  base.xAttA=v?ox+(active?(right?-1:5):(right?4:0)):x;
  base.xAttB=v?x:ox+(active?(right?-1:5):(right?4:0));
  base.reftemps=base.reftempsB=wrap?32760:100;
  base.temps=(s16)(base.reftemps+cases[t][1]+sub+(v&&!(mode&2)));
  base.yGA=base.yGB=20;base.vieA=base.vieB=1;base.scoreA=base.scoreB=12345;base.positionSANG=37;
  int hit=active&&gap>=0&&((cases[t][3+pulse]>>gap)&1);u8 want=hit?72+2*m:0;
  BarbarianState expected=base,actual=base;if(hit)expected.positionSANG=20;
  u8 got=BarbarianContact(&actual,mode);
  if(got!=want){fprintf(stderr,"target%u mode%d m%d pulse%d gap%d sub%d wrap%d got%u want%u\n",t,mode,m,pulse,gap,sub,wrap,got,want);abort();}
  assert(memcmp(&actual,&expected,sizeof actual)==0);
#ifdef BARB_CONTACT_FIXTURES
  u8 arg=mode;fwrite(&base,1,sizeof base,stdout);fwrite(&expected,1,sizeof expected,stdout);fwrite(&want,1,1,stdout);fwrite(&arg,1,1,stdout);
#endif
  count++;
 }

 /* Neutral ordinary weapons miss at overlapping boxes; real pulses retain
  * the existing point priorities/reactions/counter writes. */
 for(int v=0;v<2;v++)for(int m=0;m<2;m++)for(int enemy=46;enemy<=60;enemy+=2)for(int point=0;point<4;point++)for(int gap=0;gap<6;gap++)for(int variant=0;variant<2;variant++){
  int right=v==m,x=20,ox=x+(right?gap:-gap),bx=x+(right?4:0),height=(int[]){15,16,18,20}[point];
  BarbarianState base={0};base.sens=m?9:6;base.xA=v?ox:x;base.xB=v?x:ox;
  base.joueurA=v?enemy+m:m;base.joueurB=v?m:enemy+m;
  BarbarianBodyX(&base,v,right?15:0);
  base.yFA=base.yFB=15;base.yTA=base.yTB=16;base.yMA=base.yMB=18;base.yGA=base.yGB=20;
  int weapon=variant==0?ox+(right?4:0):ox+(enemy==56?(right?0:4):(right?-1:5));
  if(v){base.xAttA=weapon;base.yAttA=height;}else{base.xAttB=weapon;base.yAttB=height;}
  base.vieA=base.vieB=1;base.scoreA=base.scoreB=12345;base.positionSANG=37;
  BarbarianState expected=base,actual=base;u8 want=0;
  int edge=enemy<56||enemy>=60,effective=weapon+(edge?(right?1:-1):0);
  int hit=variant==1&&gap>0&&(right?effective<=bx:effective>=bx);
  if(hit){
   want=(point==0 || (point==1&&enemy==56) || (point==3&&(enemy==52||enemy==54))?72:68)+2*m;
   expected.positionSANG=height;
   if(point==0){if(v)expected.infoBdegatF++;else expected.infoAdegatF++;}
   if(point==1&&enemy!=56){if(v)expected.infoBdegatT++;else expected.infoAdegatT++;}
   if(point==3&&enemy!=52){if(v)expected.infoBdegatG++;else expected.infoAdegatG++;}
  }
  assert(BarbarianContact(&actual,v)==want);assert(memcmp(&actual,&expected,sizeof actual)==0);
#ifdef BARB_CONTACT_FIXTURES
  u8 arg=v;fwrite(&base,1,sizeof base,stdout);fwrite(&expected,1,sizeof expected,stdout);fwrite(&want,1,1,stdout);fwrite(&arg,1,1,stdout);
#endif
  count++;
 }
#ifndef BARB_CONTACT_FIXTURES
 printf("PASS: %u attack-phase roll and ordinary pulse cases, both players/facings, publication order, wrap, inactive pulses and bounded writes\n",count);
#endif
}
'''.replace('ROWS',','.join('{'+','.join(map(str,r))+'}' for r in rows))
O=R/'build/amiga-attack-roll';O.mkdir(exist_ok=True);(O/'attack.c').write_text(ns['prefix']+code);subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(O/'attack.c'),'-o',str(O/'attack')],check=True);subprocess.run([str(O/'attack')],check=True)
