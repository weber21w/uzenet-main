"""Original DX sword poses and transient art in the unused SPI bank-1 prefix."""
from export_ladx import pack4
from link_sprites import state_pixels

def export(rom, obj, out):
    sprites=[]; swings=[]
    def add(v, palette=(0,5,14,7)):
        sprites.append(bytes(pack4([palette[c] for c in v])))
        return 69+len(sprites)-1
    def half(tile,attr):
        if tile==255:return [0]*128
        v=[c for b in obj[tile*32:(tile+2)*32] for c in (b>>4,b&15)]
        return [v[(15-y if attr&64 else y)*8+(7-x if attr&32 else x)] for y in range(16) for x in range(8)]
    def pair(tiles,attrs):
        h=[half(t,a) for t,a in zip(tiles,attrs)]
        return [h[x//8][y*8+x%8] for y in range(16) for x in range(16)]
    def signed(b):return b-256 if b>127 else b
    for d in (3,2,1,0):
        state=rom[0x8910+d*2]
        for phase in (1,2,3):
            i=d*6+phase
            if rom[0x8636+i]!=255:state=rom[0x8636+i]
            body=add(state_pixels(rom,state),(0,5,6,7))
            direction=rom[0x861e+i]*2
            blade=add(pair(rom[0x80a93+direction:0x80a95+direction],rom[0x80aa3+direction:0x80aa5+direction]))
            swings.append([body,blade]+[signed(rom[a+i]) for a in (0x867e,0x8696,0x864e,0x8666)])
    poof=len(sprites)+69
    for tile in (0x32,0x30):add(pair((tile,tile),(0,32)))
    leaves=len(sprites)+69
    # Compact four-particle cut animation. Original leaf pixels; scatter stays
    # inside one 16x16 footprint so it cannot monopolize the compositor.
    leaf=half(0x28,0);ink=[(i%8,i//8,c) for i,c in enumerate(leaf) if c]
    lx=min(x for x,y,c in ink);ly=min(y for x,y,c in ink)
    for spread in (1,3,5,7):
        v=[0]*256
        for dx,dy in ((-spread,-spread),(spread,-spread),(-spread,spread),(spread,spread)):
            for x,y,c in ink:
                x=x-lx+6+dx;y=y-ly+6+dy
                if 0<=x<16 and 0<=y<16:v[y*16+x]=c
        add(v,(0,5,6,7))
    pickups=len(sprites)+69
    for tile,palette in ((0xa6,(0,5,6,7)),(0xa8,(0,5,7,7))):
        v=half(tile,0)
        add([v[y*8+x-4] if 4<=x<12 else 0 for y in range(16) for x in range(16)],palette)
    data=b''.join(sprites);assert len(data)<=0x1000,'Action graphics overlap dungeon FAT indexes'
    (out/'ACTION.DAT').write_bytes(data)
    rows=lambda values:','.join('{'+','.join(map(str,r))+'}' for r in values)
    return (f'#define ACTION_BYTES {len(data)}U\n#define ACTION_POOF {poof}\n#define ACTION_LEAVES {leaves}\n#define ACTION_PICKUPS {pickups}\n'
            +'static const s8 swing_frames[][6] PROGMEM={'+rows(swings)+'};\n'
            )
