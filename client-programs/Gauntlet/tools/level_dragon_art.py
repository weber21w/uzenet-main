"""Bake the original dragon's initial sprite pose into its static room preview.

Boss AI is not implemented. This supplies the omitted three 16x24 heads from
NES $AF78/$A783, without claiming that the static decoration is a working boss.
"""
def bake(cpu, chr_rom, ppu, refs, attrs, tiles, rgb):
    heads=[i for i in range(2,128) if cpu[0x400+i]==0x1b]
    if not heads:return None
    colors=[ppu[0x3f00+(i if i%4 else 0)]&63 for i in range(16)]
    cells={}
    def cell_pixels(cell):
        if cell not in cells:
            tile=refs[cell];pal=attrs[cell]
            cells[cell]=[colors[pal*4+((tiles[tile*16+y*2+x//4]>>(6-2*(x%4)))&3)] for y in range(8) for x in range(8)]
        return cells[cell]
    signed=lambda n:n-256 if n>=128 else n
    # The dragon uses MMC3 sprite banks 48/49, verified against FCEUX's PPU.
    sprites=chr_rom[48*1024:50*1024]
    for slot in heads:
        direction=0;pose=direction*2
        ox=cpu[0x480+slot]*2+signed(cpu[0xba1f+direction])
        oy=cpu[0x500+slot]*2+signed(cpu[0xba26+direction])+1
        attr=cpu[0xba81+pose]
        for n,address in enumerate((0xba2d,0xba3b,0xba49,0xba57,0xba65,0xba73)):
            tile=cpu[address+pose];tx=n%2;ty=n//2
            for y in range(8):
                yy=7-y if attr&128 else y
                for x in range(8):
                    xx=x if attr&64 else 7-x
                    v=((sprites[tile*16+yy]>>xx)&1)|(((sprites[tile*16+yy+8]>>xx)&1)<<1)
                    if not v:continue
                    wx,wy=ox+tx*8+x,oy+ty*8+y
                    assert 0<=wx<512 and 0<=wy<480
                    cell_pixels((wy//8)*64+wx//8)[(wy%8)*8+wx%8]=ppu[0x3f10+(attr&3)*4+v]&63
    protected=set(range(27))|set(range(128,192))|{248}
    # Keep objects present in this room, contained items, dropped sacks,
    # transformed enemies and every reachable generator strength.
    kinds=set(cpu[0x402:0x480])|{0,1,3,16,17,22,74}
    kinds.update(17 if cpu[0x580+i]&128 else cpu[0x580+i] for i in range(2,128) if cpu[0x400+i] in (4,47))
    kinds.update(28+(k-28)//3*3+d for k in kinds.copy() if 28<=k<=45 for d in range((k-28)%3+1))
    for kind in kinds:
        if kind>=76:continue
        index=cpu[0xbb90+kind]
        protected.update(cpu[a+index] for a in (0xb54e,0xb62b,0xb708,0xb7e5))
    # Tail animation uses all eight background frames, not just its initial
    # picture. Hero art no longer occupies the legacy 244..251 tile range.
    if 72 in cpu[0x402:0x480]:
        protected.update(cpu[a+cpu[0xbbd8]+f] for a in (0xb54e,0xb62b,0xb708,0xb7e5) for f in range(8))
    kinds.update(0x12+(k-0x1c)//3 for k in kinds.copy() if 0x1c<=k<=0x2d)
    for kind in kinds&{0x12,0x13,0x14,23}:
        base=cpu[0xbf92+(kind-0x12)*6+cpu[0xb]//2]
        if not base:
            base=cpu[0xbf92+(kind-0x12)*6+cpu[0xc]//2]
            if base:base+=16
        if base:protected.update(cpu[a+base+d] for a in (0xb54e,0xb62b,0xb708,0xb7e5) for d in range(8))
    free=iter(sorted(set(range(256))-set(refs)-protected))
    encoded={};changed=0
    for cell,pixels in sorted(cells.items()):
        choices=[]
        for pal in range(4):
            indices=[min(range(4),key=lambda j:sum((a-b)**2 for a,b in zip(rgb[c],rgb[colors[pal*4+j]]))) for c in pixels]
            error=sum(sum((a-b)**2 for a,b in zip(rgb[c],rgb[colors[pal*4+i]])) for c,i in zip(pixels,indices))
            choices.append((error,pal,indices))
        _,pal,indices=min(choices)
        changed+=sum(c!=colors[pal*4+i] for c,i in zip(pixels,indices))
        packed=bytes(sum(indices[y*8+h*4+x]<<(6-2*x) for x in range(4)) for y in range(8) for h in range(2))
        if packed not in encoded:
            tile=next(free);encoded[packed]=tile;tiles[tile*16:(tile+1)*16]=packed
        refs[cell]=encoded[packed];attrs[cell]=pal
    return dict(heads=len(heads),added_tiles=len(encoded),tile_ids=sorted(encoded.values()),palette_reduced_pixels=changed,animated=False,boss_ai=False)
