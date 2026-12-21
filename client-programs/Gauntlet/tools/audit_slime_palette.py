"""Inspect source background color usage in rooms containing sprite slimes."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
for level in range(101):
    cpu=(root/f'build/levels/{level:03d}.cpu').read_bytes()
    if 25 not in cpu[0x402:0x480]:continue
    ppu=(root/f'build/levels/{level:03d}.ppu').read_bytes();used=[set() for _ in range(4)]
    for ty in range(60):
        for tx in range(64):
            nt=(ty//30)*2+tx//32;x,y=tx%32,ty%30;base=0x2000+nt*1024
            tile=ppu[base+y*32+x];pal=(ppu[base+960+(y//4)*8+x//4]>>((y%4//2)*4+x%4//2*2))&3
            for row in range(8):
                lo,hi=ppu[0x1000+tile*16+row],ppu[0x1008+tile*16+row]
                used[pal].update(((lo>>b)&1)|(((hi>>b)&1)<<1) for b in range(8))
    print(level+1,[sorted(s) for s in used],list(ppu[0x3f0c:0x3f10]),list(ppu[0x3f1c:0x3f20]))
