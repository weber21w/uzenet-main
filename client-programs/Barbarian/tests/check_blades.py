"""Check cached blade metadata, source pixels, progression and attacker credit."""
from pathlib import Path
import importlib.util,json,re,subprocess,tempfile
from PIL import Image
R=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('sprites',R/'resources/make-debug-sprites.py')
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
meta=json.loads((R/'data/blade-masks.json').read_text());blob=(R/'data/BARB-SPR.DAT').read_bytes()
offset=0;pixels=poses=0
for name in m.FRAME_NAMES:
    im=Image.open(R/f'resources/gfx/{name}.png').convert('RGBA');raw,pal=m.encode_frame(im,name)
    assert blob[offset:offset+len(raw)]==raw,'Base art changed: '+name
    at=offset+len(raw);edge=meta[name];assert len(edge) in (0,7)
    steel=json.loads((R/'data/steel-masks.json').read_text())[name]
    if steel:
        size=blob[offset+len(raw)+len(m.encode_blade(im,name)[0])-1]
        data=blob[at:at+size];decoded=[];x=0;y=min(y for x,y in steel);i=0;graded={}
        while i<len(data):
            code=data[i];i+=1;low=code&63
            if low==63:y+=1;continue
            if low==62:y=data[i];i+=1;continue
            if low>=48:y+=1;x+=low-49
            else:x=low
            decoded.append([x,y]);graded[(x,y)]=code>>6
        assert set(map(tuple,decoded))==set(map(tuple,steel)),name
        for level in range(4):
            expected=set(map(tuple,edge[:(7*level+2)//3]))
            assert {p for p,g in graded.items() if g and level>=g}==expected,(name,level)
        at+=size
        assert blob[at:at+3]==bytes([min(y for x,y in steel),max(y for x,y in steel),size]);at+=3;poses+=1
    else:assert blob[at]==0;at+=1
    offset=at
    for x,y in edge:
        assert im.getpixel((x,y)) in ((72,72,72,255),(109,109,145,255)),(name,x,y)
        pixels+=1
    levels=[edge[:(len(edge)*level+2)//3] for level in range(4)]
    assert all(set(map(tuple,levels[i]))<=set(map(tuple,levels[i+1])) for i in range(3))
    if len(edge)>=3:assert len(levels[0])==0<len(levels[1])<len(levels[2])<len(levels[3])
assert offset==int(re.search(r'BARB_SPR_DATA_SIZE\s+(\d+)',(R/'data/sprite-spanfmt.inc').read_text())[1])
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',
               (R/'Barbarian.h').read_text(),re.S)[0]
code='''#include <stdint.h>
#include <assert.h>
#include <string.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;typedef int32_t s32;
#define BARB_NOINLINE
'''+state+'\nu8 barbHudPhase;\n#include "platform/blade.inc"\n'+'''
int main(void){
 for(u8 victim=0;victim<2;victim++)for(u8 state=69;state<=81;state++)for(u8 blood=0;blood<2;blood++){
  BarbarianState g={0},saved;g.vieA=g.vieB=12;if(victim){g.joueurB=state;g.sangB=blood;}else{g.joueurA=state;g.sangA=blood;}saved=g;
  bladeLevel[0]=bladeLevel[1]=0;
  u8 wanted=state!=72&&state!=74&&(blood||state>=80);
  for(u8 n=0;n<6;n++){
   barbHudPhase=255;BladeHit(&g,victim);
   if(state>=80){if(victim)saved.vieB=0;else saved.vieA=0;assert(barbHudPhase==(victim<<1));}
   else assert(barbHudPhase==255);
   assert(!memcmp(&g,&saved,sizeof g));
   assert(!bladeLevel[victim]);assert(bladeLevel[victim^1]==(wanted?(state>=80?3:(n<3?n+1:3)):0));
  }
 }
}
'''
with tempfile.TemporaryDirectory() as d:
    p=Path(d);(p/'check.c').write_text(code)
    subprocess.run(['gcc','-O2','-I'+str(R),str(p/'check.c'),'-o',str(p/'check')],check=True)
    subprocess.run([str(p/'check')],check=True)
report=dict(passed=True,poses=poses,blade_pixels=pixels,stages=3,base_art_unchanged=True,
    attacker_only=True,saturation=True,redirected_kick_excluded=True,metadata_bytes=offset-21044,steel_color=7,decap_immediate_full=True)
(R/'build/blades-check.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
