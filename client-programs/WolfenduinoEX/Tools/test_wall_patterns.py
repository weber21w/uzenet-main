"""Compare packed wall patterns with the existing physical-bit renderer LUT."""
from pathlib import Path
import json, os, subprocess

root=Path(__file__).resolve().parents[1];out=root/'build/wall-pattern-test'
out.mkdir(exist_ok=True)
renderer=(root/'Game/Renderer.c').read_text()
start=renderer.index('static const uint8_t Renderer_wallPhysicalColourLut[32]')
end=renderer.index('\n};',start)+3
reference=renderer[start:end]
body=r'''
#include <stdint.h>
#include <assert.h>
#include "WallPatterns.h"
REFERENCE
int main(void){
 for(unsigned side=0;side<2;side++)
  for(unsigned texel=0;texel<4;texel++)
   for(unsigned parity=0;parity<2;parity++){
    unsigned index=side*16+texel*4+parity*2;
    unsigned even=Renderer_wallPhysicalColourLut[index];
    unsigned odd=Renderer_wallPhysicalColourLut[index+1];
    unsigned expected=0;
    for(unsigned bit=0;bit<8;bit++){
     unsigned yParity=(bit-WOLF3D_SBUFFER_Y_OFFSET)&1;
     if(yParity?odd:even)expected|=1u<<bit;
    }
    assert(Renderer_wallPatternLut[side*8+texel*2+parity]==expected);
   }
 return 0;
}
'''.replace('REFERENCE',reference)
source=out/'patterns.c';source.write_text(body)
cc=os.environ.get('HOST_CC','C:/MinGW/bin/gcc.exe')
os.environ['PATH']=str(Path(cc).parent)+os.pathsep+os.environ['PATH']
cases=0
for invert in (0,1):
 for gray in (0,1):
  for offset in (0,1):
   exe=out/f'patterns-{invert}-{gray}-{offset}.exe'
   subprocess.run([cc,'-std=c99','-O2','-I'+str(root/'Game'),
      f'-DWOLF3D_MODE23_INVERT_OUTPUT={invert}',f'-DWOLF3D_WALL_GRAY_STIPPLE={gray}',
      f'-DWOLF3D_SBUFFER_Y_OFFSET={offset}',str(source),'-o',str(exe)],check=True)
   subprocess.run([str(exe)],check=True);cases+=16
report=dict(passed=True,cases=cases,configurations=8)
(out/'checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
