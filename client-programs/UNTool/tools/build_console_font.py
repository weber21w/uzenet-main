#!/usr/bin/env python3
"""Generate Mode 80 ASCII + QR block glyphs with the stock cycle-exact generator.
All retained pixels are copied unchanged; unused CP437 glyphs become space.
"""
import argparse, pathlib, subprocess, tempfile, shutil
p=argparse.ArgumentParser();p.add_argument('--kernel',type=pathlib.Path,required=True);p.add_argument('--output',type=pathlib.Path,required=True);a=p.parse_args()
with tempfile.TemporaryDirectory(prefix='UNTool-font-') as td:
 d=pathlib.Path(td)
 for name in ('tilegen.c','tileset.h'):shutil.copyfile(a.kernel/'videoMode80/generators'/name,d/name)
 (d/'font.c').write_text(r'''#define main generate_font
#include "tilegen.c"
#undef main
int main(void){
 for(unsigned tile=0;tile<256;tile++){
  if((tile>=32 && tile<=126)||tile==219||tile==220||tile==223) continue;
  for(unsigned y=0;y<8;y++) for(unsigned x=0;x<17;x++)
   header_data[((tile/8)*8+y)*width+(tile%8)*17+x]=header_data[(4*8+y)*width+x];
 }
 return generate_font();
}
''')
 subprocess.run(['cc','-std=c99','-O2',str(d/'font.c'),'-o',str(d/'font')],check=True)
 result=subprocess.run([str(d/'font')],check=True,capture_output=True)
 a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(result.stdout)
 print(next(line for line in result.stdout.decode().splitlines() if "Mode 80 tileset" in line))
