#!/usr/bin/env python3
"""Check the renderer's clipped-X interpolation against rounded rational Y."""
from pathlib import Path
import re
import subprocess

root = Path(__file__).resolve().parents[1]
source = (root / 'DoomWireframe.c').read_text()
step = re.search(r'typedef struct \{\n    int16_t y;.*?(?=static void doom_clip_reset)', source, re.S).group()
out = root / 'flash_test'
out.mkdir(exist_ok=True)
probe = out / 'check-line-step.c'
probe.write_text('#include <stdint.h>\n#include <stdio.h>\n' + step + r'''
int main(void){
 unsigned long checks=0;
 for(unsigned dx=1;dx<128;dx++)for(int dy=-4096;dy<=4096;dy++){
  DoomYStep st;doom_ystep_init(&st,0,dy,dx);
  for(unsigned x=0;x<=dx;x++){
   int expected=((dy<0?-dy:dy)*(int)x+(int)(dx/2))/(int)dx;
   if(dy<0)expected=-expected;
   if(st.y!=expected){fprintf(stderr,"FAIL dx=%u dy=%d x=%u: %d != %d\n",dx,dy,x,st.y,expected);return 1;}
   checks++;doom_ystep_next(&st);
  }
 }
 DoomYStep single;doom_ystep_init(&single,17,-200,0);doom_ystep_next(&single);
 if(single.y!=17)return 1;
 printf("PASS: %lu interpolation samples, both slope signs, clipped widths 1..127 and zero-width point\n",checks);
}
''')
binary = out / 'check-line-step'
subprocess.run(['gcc', '-std=gnu17', '-O2', str(probe), '-o', str(binary)], check=True)
subprocess.run([str(binary)], check=True)
