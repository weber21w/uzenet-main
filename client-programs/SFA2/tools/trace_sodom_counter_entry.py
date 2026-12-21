"""Trace the original instruction that attaches Rose/Rolento's super victim."""
import subprocess,json
from capture_final_specials import R,plan
s=(R/'build/capture-next-specials.cpp').read_text()
s=s.replace('    unsigned pc=Registers.PBPC;', '''    unsigned pc=Registers.PBPC;
    static unsigned previous_pc=0,previous_state=0,ring[256][7],cursor=0;
    ring[cursor][0]=pc;ring[cursor][1]=Registers.A.W;ring[cursor][2]=Registers.X.W;ring[cursor][3]=Registers.Y.W;ring[cursor][4]=ramword(0x28);ring[cursor][5]=ramword(0);ring[cursor][6]=ramword(2);cursor=(cursor+1)&255;
    if(tick>=2400&&Memory.RAM[0x7b6]==22&&previous_state!=22){
        static FILE*f=nullptr;if(!f)f=fopen((output_dir+"/attach.csv").c_str(),"w");
        static FILE*g=nullptr;if(!g)g=fopen((output_dir+"/attach-path.csv").c_str(),"w");
        for(unsigned n=0;n<256;n++){unsigned*r=ring[(cursor+n)&255];fprintf(g,"%u,%06x,%u,%u,%u,%u,%u,%u\\n",tick,r[0],r[1],r[2],r[3],r[4],r[5],r[6]);}
        fprintf(f,"%u,%06x,%u,%u,",tick,previous_pc,Registers.D.W,ramword(0x28));
        for(unsigned n=0;n<64;n++)fprintf(f,"%02x",Memory.RAM[n]);fputc('\\n',f);
    }
    previous_pc=pc;previous_state=Memory.RAM[0x7b6];
    ''',1)
s=s.replace('pc==0xc10773)', 'pc==0xc10773||pc==0xc10631||pc==0xc1065f||pc==0xc1067c||pc==0xc106f2||pc==0xc10558||pc==0xc1084b)')
(R/'build/capture-sodom-counter-entry.cpp').write_text(s)
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],'build/capture-sodom-counter-entry.cpp','tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o','build/capture-sodom-counter-entry.exe'],cwd=R,check=True)

out=R/'build/reference-timing/sodom-counter-entry';out.mkdir(exist_ok=True)
cases=json.loads((R/'build/reference-timing/sodom-counter-ranges/plan.json').read_text())
cases=[c for c in cases if c['name']=='counter-2048-108-145-40']
(out/'plan.json').write_text(json.dumps(cases,indent=2))
inputs=[c['inputs'].get(str(t),0) for c in cases for t in range(720)]
p=out/'inputs.txt';p.write_text(' '.join(map(str,inputs)))
subprocess.run([str(R/'build/capture-sodom-counter-entry.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),'3120','2400','6','0','--sagat','14',str(p),'65535'],cwd=R,check=True)
