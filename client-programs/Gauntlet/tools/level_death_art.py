"""Bake Death's eight NES sprite facings into reusable background tiles."""
class TileBudgetError(RuntimeError):pass

def bake(cpu,ppu,refs,attrs,tiles,rgb,kind=24,frames=8,reserved=(),reserve_marker=True):
    slots=[i for i in range(2,128) if cpu[0x400+i]==kind]
    if not slots:return bytes(frames*5)
    protected=set(refs)|set(reserved)|({248} if reserve_marker else set())
    addresses=(0xb54e,0xb62b,0xb708,0xb7e5)
    kinds=set(cpu[0x402:0x480])|{1,16,17,0x48,0x4a}
    kinds.update((17 if cpu[0x580+i]&128 else cpu[0x580+i]) for i in range(2,128) if cpu[0x400+i]==4)
    kinds.update(28+(k-28)//3*3+d for k in kinds.copy() if (28<=k<=36 or 43<=k<=45) for d in range(3 if k<43 else (k-28)%3+1))
    # New strong-grunt generators need only their current and lower stages.
    for index in set(range(1,95))|{cpu[0xbb90+k] for k in kinds if k<76 and (reserve_marker or k not in (24,25,27,75))}:
        protected.update(cpu[a+index] for a in addresses)
    # Protect the live families actually selected by this room, including
    # generated actors. Unused CHR family ranges may hold baked sprite art.
    families=set(cpu[0x402:0x480])
    families.update(0x12+(k-0x1c)//3 for k in families.copy() if (0x1c<=k<=0x24 or 43<=k<=45))
    for family in families&{18,19,20,22,23}:
        base=cpu[0xbf92+(family-18)*6+cpu[0x0b]//2]
        if not base:
            base=cpu[0xbf92+(family-18)*6+cpu[0x0c]//2]
            if base:base+=16
        if base:protected.update(cpu[a+base+d] for a in addresses for d in range(8))
    free=iter(sorted(set(range(256))-protected))
    encoded={bytes(tiles[t*16:(t+1)*16]):t for t in sorted(protected)};art=bytearray()
    colors=[ppu[0x3f00+(i if i%4 else 0)]&63 for i in range(16)]
    for direction in range(frames):
        index=cpu[0xbb90+kind]+direction;attr=cpu[0xb942+index]
        source=[ppu[0x3f10+(attr&3)*4+i]&63 for i in range(4)]
        choices=[]
        for pal in range(4):
            mapping=[0]+[min(range(1,4),key=lambda j:sum((a-b)**2 for a,b in zip(rgb[source[i]],rgb[colors[pal*4+j]]))) for i in range(1,4)]
            error=sum(sum((a-b)**2 for a,b in zip(rgb[source[i]],rgb[colors[pal*4+mapping[i]]])) for i in range(1,4))
            choices.append((error,pal,mapping))
        _,pal,mapping=min(choices)
        for address in addresses:
            tile=cpu[address+index];pixels=[]
            for y in range(8):
                yy=7-y if attr&128 else y
                for x in range(8):
                    bit=x if attr&64 else 7-x
                    pixels.append(mapping[((ppu[tile*16+yy]>>bit)&1)|(((ppu[tile*16+yy+8]>>bit)&1)<<1)])
            packed=bytes(sum(pixels[y*8+h+j]<<(6-2*j) for j in range(4)) for y in range(8) for h in (0,4))
            if packed not in encoded:
                try:target=next(free)
                except StopIteration:raise TileBudgetError(('Sprite bake exhausted tiles',cpu[0xa3],kind,direction,len(protected),len(encoded),pal,choices))
                encoded[packed]=target;tiles[target*16:(target+1)*16]=packed
            art.append(encoded[packed])
        art.append(pal)
    for slot in slots:
        x,y=cpu[0x480+slot]//4,cpu[0x500+slot]//4
        frame=8 if kind==25 else 0
        for n in range(4):refs[(y+n//2)*64+x+n%2]=art[frame*5+n];attrs[(y+n//2)*64+x+n%2]=art[frame*5+4]
    return art
