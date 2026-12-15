"""Read the maintained AVR route bytes; never maintain a second route graph."""
from pathlib import Path
import re
root=Path(__file__).resolve().parent
text=(root/'../client-programs/JumpnBump/gameplay/jnb_bot_routes.inc').read_text()
out=['/* Generated from the cartridge route table. */']
for name,shape in [('jnb_nav_points','[28][2]'),('jnb_nav_edges','[28][4]'),('jnb_nav_routes','[295]')]:
 body=text.split(name+':',1)[1].split('.size',1)[0]
 values=[int(x.strip(),0) for line in body.splitlines() if '.byte' in line for x in line.split('.byte',1)[1].split(',')]
 out.append('const unsigned char '+name+shape+'={'+','.join(map(str,values))+'};')
(root/'build/routes.c').write_text('\n'.join(out)+'\n')
