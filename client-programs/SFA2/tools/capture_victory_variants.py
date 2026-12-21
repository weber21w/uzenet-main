"""Capture real KO victories with held buttons, including original PPU art."""
import concurrent.futures,json,os,subprocess,sys
from pathlib import Path
from capture_next_specials import P,K
R=Path(__file__).resolve().parents[1];O=Path(os.environ.get('SFA2_WIN_CAPTURE_OUT',str(R/'build/victory-variants-delays')));O.mkdir(exist_ok=True)
core=R/'build/voice-restoration/snes9x'
s=(R/'tools/capture_voice_reference.cpp').read_text()
s=s.replace('#include <cstdio>','#include <cstdio>\n#include <cstring>\n#include <set>')
s=s.replace('#include "memmap.h"','#include "memmap.h"\n#include "ppu.h"')
s=s.replace('void sfa_instruction_cpp(){','static std::string victory_folder;\nstatic unsigned origin[2][4],visible_origin[2][4];\nstatic unsigned word(unsigned a){return Memory.RAM[a]+256*Memory.RAM[a+1];}\nvoid sfa_instruction_cpp(){\n unsigned here=Registers.PBPC;\n if((here==0xc05b5a||here==0xc05c7b)&&(Registers.X.W==0x700||Registers.X.W==0x980)){unsigned a=Registers.X.W;auto &o=origin[a==0x980];o[0]=word(a+9)-word(0x1589);o[1]=word(a+12)+word(0x158c)-47;o[2]=Memory.RAM[a+0x21];o[3]=Memory.RAM[a+0x13];}')
s=s.replace('    if(!commands)return;','''    if(getenv("SFA2_WIN_TRACE")&&Memory.RAM[0x705]==8&&Memory.RAM[0x706]<=6&&Registers.X.W==0x700){
        static std::set<unsigned> pcs;static FILE*trace=nullptr;
        if(pcs.insert(pc).second){if(!trace)trace=fopen((victory_folder+"/selector.csv").c_str(),"w");
            unsigned at=pc&0x3fffff;fprintf(trace,"%u,%06x,%02x%02x%02x%02x,%04x,%04x,%04x,%02x,%04x,%04x\\n",capture_tick,pc,Memory.ROM[at],Memory.ROM[at+1],Memory.ROM[at+2],Memory.ROM[at+3],Registers.A.W,Registers.X.W,Registers.Y.W,Registers.P.B.l,Registers.D.W,word(0x71a));fflush(trace);}
    }
    if(!commands)return;''')
s=s.replace('    if(!commands)return;','''    if(getenv("SFA2_WIN_FORCE_VARIANTS")&&pc==0xc1e993&&Registers.X.W==0x700&&Memory.RAM[0x705]==8){
        unsigned variant=capture_tick/atoi(getenv("SFA2_WIN_PERIOD"));
        Memory.RAM[0x778]=(Memory.RAM[0x7a2]==2&&variant>=4)?(variant==4?1:3):variant;
        Memory.RAM[0]=(Memory.RAM[0x7a2]==2&&variant>=4)?0x27:0x23+variant;
    }
    if(!commands)return;''')
s=s.replace('void sfa_capture_begin_cpp(){}','''static unsigned char visible_ram[131072],visible_vram[65536];
static SPPU visible_ppu;
void sfa_capture_begin_cpp(){memcpy(visible_ram,Memory.RAM,sizeof(visible_ram));memcpy(visible_vram,Memory.VRAM,sizeof(visible_vram));visible_ppu=PPU;memcpy(visible_origin,origin,sizeof(origin));}
static unsigned victory_period;
static std::set<std::pair<unsigned,unsigned>>seen;
static void dump(const std::string&p,const void*d,size_t n){FILE*f=fopen(p.c_str(),"wb");fwrite(d,1,n,f);fclose(f);}
''')
s=s.replace('static void video(const void*,unsigned,unsigned,size_t){}','''static void video(const void*,unsigned width,unsigned height,size_t){
 if(std::string(capture_stage)!="combat"||visible_ram[0x705]!=8||visible_ram[0x706]!=6)return;
 unsigned variant=capture_tick/victory_period,pose=visible_origin[0][2];
 if(!seen.insert({variant,pose}).second)return;
 char name[64];snprintf(name,sizeof(name),"/v-%u-%03u",variant,pose);std::string base=victory_folder+name;
 dump(base+".wram",visible_ram,sizeof(visible_ram));dump(base+".vram",visible_vram,sizeof(visible_vram));
 dump(base+".cgram",visible_ppu.CGDATA,512);dump(base+".oam",visible_ppu.OAMData,544);
 FILE*f=fopen((base+".json").c_str(),"w");fprintf(f,"{\\"field\\":%u,\\"variant\\":%u,\\"width\\":%u,\\"height\\":%u,\\"obj_base\\":%u,\\"obj_select\\":%u,\\"obj_size\\":%u,\\"draw_origins\\":[[%u,%u,%u,%u],[%u,%u,%u,%u]]}\\n",capture_tick,variant,width,height,visible_ppu.OBJNameBase,visible_ppu.OBJNameSelect,visible_ppu.OBJSizeSelect,visible_origin[0][0],visible_origin[0][1],visible_origin[0][2],visible_origin[0][3],visible_origin[1][0],visible_origin[1][1],visible_origin[1][2],visible_origin[1][3]);fclose(f);
}''')
s=s.replace('int main(int argc,char**argv){','int main(int argc,char**argv){\n victory_folder=argv[2];victory_period=atoi(argv[5]);')
(O/'capture.cpp').write_text(s)
includes=[core/p for p in ('','libretro','libretro/libretro-common/include','apu','apu/bapu')]
with(O/'build.log').open('w')as log:
 subprocess.run(['g++','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+str(p)for p in includes],
  str(O/'capture.cpp'),*[str(p)for p in core.rglob('*.o')],'-lz','-lpthread','-o',str(O/'capture')],stdout=log,stderr=log,check=True)
roster=[('ryu',0),('ken',1),('sagat',11),('charlie',3),('chun-li',4),('guy',7),('dan',12),('m-bison',10),('birdie',8),('akuma',2),('zangief',16),('dhalsim',15),('adon',5),('sakura',13)]
def capture(item):
 name,identity=item;folder=O/name;folder.mkdir(exist_ok=True)
 if(folder/'complete').exists():return
 period=1200;cases=[]
 force=bool(os.environ.get('SFA2_WIN_FORCE_VARIANTS'))
 rom=(R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
 count=rom[0x1fdbbe+identity]+1+(identity in(4,12))+2*(identity==2)
 for n,held in enumerate(([0]*count)if force else P+K):
  delay=0 if force else n*17
  inputs={t:(P[0]if identity==15 else P[2])for t in range(126+delay,130+delay)}
  inputs.update({t:held for t in range(200+delay,900)})
  cases.append(dict(held_button=held,attack_delay=delay,inputs=inputs))
 (folder/'plan.json').write_text(json.dumps(dict(original_id=identity,period=period,cases=cases),indent=2)+'\n')
 (folder/'inputs.txt').write_text(' '.join(str(c['inputs'].get(t,0))for c in cases for t in range(period)))
 with(folder/'capture.log').open('w')as log:
  subprocess.run([str(O/'capture'),str(R/'assets/Street Fighter Alpha 2 (USA).sfc'),str(folder),str(identity),str(folder/'inputs.txt'),str(period),'2','0'],cwd=R,env=dict(os.environ,SFA2_VOICE_COMMANDS='1',SFA2_VOICE_STEPS='1',SFA2_WIN_PERIOD=str(period)),stdout=log,stderr=log,check=True)
 (folder/'complete').write_text('complete\n');print('Captured victory variants',name,flush=True)
if len(sys.argv)>1:roster=[v for v in roster if v[0]in sys.argv[1:]]
with concurrent.futures.ThreadPoolExecutor(max_workers=4)as pool:list(pool.map(capture,roster))
