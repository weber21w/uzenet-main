"""Controller-driven SNES captures for Birdie, Akuma and Zangief.

Each case restores the same state; no attack state/timing is injected.
near/far fixtures differ only in starting positions and supplied super meter.
"""
import json,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1]
P=[1<<n for n in (1,9,10)];K=[1<<n for n in (0,8,11)]
F,B,D,U=[1<<n for n in (7,6,5,4)]
def schedule(name,strength=0,level=False):
 e={};p=sum(P[:strength+1]) if level else P[strength];k=sum(K[:strength+1]) if level else K[strength]
 def seq(dirs,button,t=126,step=2):
  for n,d in enumerate(dirs):
   for j in range(step):e[t+n*step+j]=d
  e[t+(len(dirs)-1)*step]|=button
 if name in ('hadou','air-hadou','hyakki'):seq([D,D|F,F]+([U|F,U] if name=='hyakki' else []),p)
 elif name=='red-hadou':seq([F,D|F,D,D|B,B],p)
 elif name=='shoryu':seq([F,D,D|F],p)
 elif name in ('tatsu','air-tatsu','roll'):seq([D,D|B,B],p if name=='roll' else k)
 elif name=='gou-hadou':seq([F,D|F,D,D|B,B,F,D|F,D,D|B,B],p)
 elif name in ('gou-shoryu','tenma','revenger-p','revenger-k','aerial-russian'):
  d=B if name=='gou-hadou' else F
  seq([D,D|d,d,D,D|d,d],k if name in ('revenger-k','aerial-russian') else p)
 elif name in ('bullhead','the-birdie'):
  e.update({t:B for t in range(10,126)})
  seq([F,B,F] if name=='the-birdie' else [F],p)
 elif name=='bullhorn':
  e.update({t:P[0]|P[1] for t in range(10,126+strength*90)})
 elif name in ('chain','bandit','spd','suplex','final-atomic'):
  if name=='final-atomic':e[96]=e[97]=U;seq([D,B,U,F,D,B,U,F,D],p,step=2)
  else:seq([F,D,B,U],k if name in ('bandit','suplex') else p,step=1)
 elif name in ('lariat-p','lariat-k'):e[130]=sum(P if name=='lariat-p' else K)
 elif name=='flat':seq([F,D,D|F],p)
 elif name.startswith('teleport'):
  d=B if '-back-' in name else F;seq([d,D,D|d],sum(P if name.endswith('p') else K))
 elif name=='demon':
  e.update({126:P[0],130:P[0],134:F,138:F|K[0],142:F|P[2]})
 else:raise ValueError(name)
 if name in ('air-hadou','air-tatsu','tenma'):e[108]=U
 # Keep the final attack edge visible across the SNES scheduler's skipped
 # video fields. Direction changes still follow the specified motion.
 for t,v in list(e.items()):
  if v&sum(P+K):
   for j in (1,2):e.setdefault(t+j,v)
 return e

groups={
 'birdie':[(30,'bullhead',False),(33,'bullhorn',False),(36,'chain',False),(39,'bandit',False),(42,'the-birdie',True),(45,'revenger-p',True),(48,'revenger-k',True)],
 'akuma':[(30,'hadou',False),(33,'red-hadou',False),(36,'shoryu',False),(39,'tatsu',False),(42,'gou-hadou',True),(45,'gou-shoryu',True),(48,'tenma',True),(72,'air-hadou',False),(75,'air-tatsu',False),(84,'hyakki',False),(87,'roll',False)],
 'zangief':[(30,'spd',False),(33,'suplex',False),(36,'lariat-p',False),(39,'lariat-k',False),(42,'final-atomic',True),(45,'aerial-russian',True),(72,'flat',False)]}
def cases(name):
 result=[dict(profile=base+s,name=move,strength=s,super=level,inputs=schedule(move,s,level)) for base,move,level in groups[name] for s in range(3)]
 if name=='akuma':
  for profile,move in enumerate(('teleport-forward-p','teleport-back-p','teleport-forward-k','teleport-back-k','demon'),78):result.append(dict(profile=profile,name=move,strength=2,super=move=='demon',inputs=schedule(move,2)))
 return result

def build(trace=False):
 s=(R/'tools/capture_roster.cpp').read_text()
 s=s.replace('static bool super_capture','static FILE *interaction_steps,*compact_steps;\nstatic bool compact_active;\nstatic std::vector<unsigned> special_inputs;\nstatic unsigned special_period=720,special_gap;\nstatic bool super_capture',1)
 s=s.replace('    unsigned pc=Registers.PBPC;','''    unsigned pc=Registers.PBPC;
    if(special_fixture==14&&pc==0xc1c02f&&Registers.X.W==0x700){
        if(!interaction_steps)interaction_steps=fopen((output_dir+"/interaction-steps.bin").c_str(),"wb");
        fwrite(&tick,4,1,interaction_steps);fwrite(Memory.RAM+0x700,1,256,interaction_steps);fwrite(Memory.RAM+0x980,1,256,interaction_steps);
    }''',1)
 s=s.replace('    if(motion_capture){','''    if(special_fixture==14){
        if(pc==0xc1c363&&Registers.X.W==0x700)compact_active=true;
        if(pc==0xc02b10){
            if(!compact_steps)compact_steps=fopen((output_dir+"/compact-steps.bin").c_str(),"wb");
            fwrite(&tick,4,1,compact_steps);fwrite(Memory.RAM+0x700,1,256,compact_steps);fwrite(Memory.RAM+0x980,1,256,compact_steps);
            unsigned d=ramword(0x71c),a=ramword(0x7dc)+Memory.RAM[d+3]*28;
            fwrite(Memory.RAM+d,1,16,compact_steps);fwrite(Memory.RAM+a,1,28,compact_steps);
            fputc(Memory.RAM[0x1d7f],compact_steps);fputc(compact_active,compact_steps);compact_active=false;
        }
        return;
    }
    if(motion_capture){''',1)
 if trace:
  s=s.replace('    if(special_fixture==14){\n        if(pc==0xc1c363', '''    if(special_fixture==14){
        if((pc==0xc104f9||pc==0xc1fe2a||pc==0xc1fe2e||pc==0xc10773)&&ramword(0x28)==0x700){
            static FILE *g=nullptr;if(!g)g=fopen((output_dir+"/grab-checks.csv").c_str(),"w");
            fprintf(g,"%u,%06x,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\\n",tick,pc,Memory.RAM[0x707],ramword(0),ramword(2),ramword(4),ramword(6),ramword(0x709),ramword(0x70c),ramword(0x989),ramword(0x98c),Memory.RAM[0x776],Memory.RAM[0x777]);
        }
        if(pc>=0xc10000&&pc<0xc80000&&(ramword(0x28)==0x700||Registers.X.W==0x700)&&!motion_seen[pc-0xc00000]){
            motion_seen[pc-0xc00000]=1;
            if(!motion_code)motion_code=fopen((output_dir+"/executed-code.csv").c_str(),"w");
            fprintf(motion_code,"%u,%06x,%u,%u,%u,%u,%u,%u\\n",tick,pc,Registers.P.B.l,Registers.DB,Registers.D.W,Registers.A.W,Registers.X.W,Registers.Y.W);
        }
        if(pc==0xc1c363''',1)
 s=s.replace('    if(sagat_capture){','    if(special_fixture==14)return;\n    if(sagat_capture){',1)
 s=s.replace('    const unsigned attacks[]=', '''    if(special_fixture==14){FILE*f=fopen(argv[9],"r");unsigned value;while(fscanf(f,"%u",&value)==1)special_inputs.push_back(value);fclose(f);special_gap=atoi(argv[10]);if(argc>11)special_period=atoi(argv[11]);}
    const unsigned attacks[]=''',1)
 start=s.index('                unsigned phase=(tick-2400)/360,s=(tick-2400)%360;')
 end=s.index('            }else if(motion_capture){',start)
 old=s[start:end]
 s=s[:start]+'''                if(special_fixture==14){
                    unsigned index=tick-2400,age=index%special_period;
                    if(age==0){retro_unserialize(initial.data(),initial.size());Memory.RAM[0x7be]=144;Memory.RAM[0x7bf]=0;}
                    Memory.RAM[0xf4]=0;
                    if(age==125){unsigned gap=special_gap==65535?special_inputs[index]>>16:special_gap;unsigned x=ramword(0x709)+(gap>=400?180:gap);Memory.RAM[0x989]=x;Memory.RAM[0x98a]=x>>8;
                        if(gap==999){Memory.RAM[0x9b0]=1;Memory.RAM[0x709]=100;Memory.RAM[0x70a]=0;Memory.RAM[0x989]=24;Memory.RAM[0x98a]=1;}
                        if(gap>=400){Memory.RAM[0x98c]=Memory.RAM[0x9cc]=16;Memory.RAM[0x98d]=Memory.RAM[0x9cd]=0;}}
                    if(special_gap==999&&age==225){Memory.RAM[0x989]=20;Memory.RAM[0x98a]=0;}
                    if(tick==2400){FILE*f=fopen((output_dir+"/initial.wram").c_str(),"wb");fwrite(Memory.RAM,1,131072,f);fclose(f);}
                    if(index<special_inputs.size()){masks[0]=special_inputs[index]&65535;masks[1]=special_gap==65535&&age==125?0:special_inputs[index]>>16;}
                }else{
'''+old+'                }\n'+s[end:]
 (R/'build/capture-next-specials.cpp').write_text(s)
 inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
 subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],'build/capture-next-specials.cpp','tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o','build/capture-next-specials.exe'],cwd=R,check=True)

if __name__=='__main__':
 if '--reuse' not in sys.argv:build()
 for name,char in (('birdie',8),('akuma',2),('zangief',16)):
  if len(sys.argv)>1 and name not in sys.argv:continue
  plan=cases(name)
  for variant,gap in (('far',180),('near',20)):
   out=R/f'build/reference-timing/{name}-specials-{variant}';out.mkdir(exist_ok=True)
   (out/'plan.json').write_text(json.dumps(plan,indent=2))
   inputs=[case['inputs'].get(t,0) for case in plan for t in range(720)]
   path=out/'inputs.txt';path.write_text(' '.join(map(str,inputs)))
   print(name,variant,len(plan),'actions',flush=True)
   subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+len(inputs)),'2400',str(char),'0','--sagat','14',str(path),str(gap)],cwd=R,check=True)
