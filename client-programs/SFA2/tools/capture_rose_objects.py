"""Trace Rose object handlers, including objects whose X is not the actor."""
import json,subprocess
from capture_final_specials import R,plan
from capture_next_specials import P,D,F,B
s=(R/'build/capture-next-specials.cpp').read_text()
s=s.replace('(ramword(0x28)==0x700||Registers.X.W==0x700)', '(tick>=2400)')
s=s.replace('if(pc==0xc02b10){','''if(pc==0xc02b10){
            static FILE *objects=nullptr;if(!objects)objects=fopen((output_dir+"/objects.bin").c_str(),"wb");
            fwrite(&tick,4,1,objects);fwrite(Memory.RAM+0x700,1,0x1900,objects);
''',1)
p=R/'build/capture-rose-objects.cpp';p.write_text(s)
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],str(p),'tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o','build/capture-rose-objects.exe'],cwd=R,check=True)
for variant in ('reflect','illusion'):
 out=R/f'build/reference-timing/rose-objects-{variant}';out.mkdir(exist_ok=True)
 cases=[]
 for strength in range(3):
  c=next(c for c in plan('rose') if c['profile']==(36 if variant=='reflect' else 48)+strength)
  c=dict(c,inputs=dict(c['inputs']))
  if variant=='reflect':
   # P2 faces left, so its forward is the physical left direction.
   for n,d in enumerate((D,D|B,B)):
    for j in range(4):c['inputs'][116+n*4+j]=c['inputs'].get(116+n*4+j,0)|((d|(P[0] if n==2 else 0))<<16)
  else:
   for t in range(240,245):c['inputs'][t]=P[2]
  cases.append(c)
 (out/'plan.json').write_text(json.dumps(cases,indent=2))
 p=out/'inputs.txt';p.write_text(' '.join(str(c['inputs'].get(t,0)) for c in cases for t in range(720)))
 with (out/'capture.log').open('w') as log:
  subprocess.run([str(R/'build/capture-rose-objects.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+720*len(cases)),'2400','9','0','--sagat','14',str(p),'80'],cwd=R,stdout=log,stderr=subprocess.STDOUT,check=True)
 print(variant,'captured',flush=True)
