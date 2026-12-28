"""Native CPU1 fruit score sprites, sharing the tutorial's sparse popup atlas."""
def build(root,palette,fast_encode,tutorial):
    cpu1=b''.join((root/f'assets/arcade/dd1a.{n}').read_bytes() for n in (5,6))
    return append_words(root,palette,fast_encode,tutorial,[(cpu1[0x1b57+stage*4+3],0x64) for stage in range(18)],0)

def append_words(root,palette,fast_encode,tutorial,words,colour,crop_y=4,height=8,opaque_black=False):
    assets=root/'assets/arcade'
    rom=b''.join((assets/f'dd1.{n}').read_bytes() for n in (15,14,13,12))
    clut=(assets/'136007.111').read_bytes();master=(assets/'136007.113').read_bytes()
    def rgb(v):return ((v&7)*255//7,((v>>3)&7)*255//7,((v>>6)&3)*255//3)
    def prom(v):return (33*(v&1)+71*((v>>1)&1)+151*((v>>2)&1),33*((v>>3)&1)+71*((v>>4)&1)+151*((v>>5)&1),71*((v>>6)&1)+151*((v>>7)&1))
    colours=[]
    for pen in range(4):
        index=clut[colour*4+pen]&15;target=prom(master[16+index])
        colours.append(15 if not pen or index==15 or (target==(0,0,0) and not opaque_black) else min(range(15),key=lambda n:sum((a-b)**2 for a,b in zip(rgb(palette[n]),target))))
    atlas=[tutorial['score_tiles'][n:n+32] for n in range(0,len(tutorial['score_tiles']),32)]
    before=len(atlas);indices=[]
    for pair in words:
        for code in pair:
            for q in range(2*(height//8)):
                pixels=[]
                for y in range(crop_y+(q//2)*8,crop_y+(q//2+1)*8):
                    for x in range((q%2)*8,(q%2+1)*8):
                        at=((y&8)<<1)+(((x&8)^8)<<2)+(7-(x&7))+2*(y&4)
                        b=rom[code*64+at];pen=int(bool(b&(8>>(y&3))))+2*int(bool(b&(128>>(y&3))))
                        pixels.append(colours[pen])
                if all(p==15 for p in pixels):indices.append(255);continue
                packed=list(fast_encode(bytes(pixels[n]|(pixels[n+1]<<4) for n in range(0,64,2))))
                if packed not in atlas:atlas.append(packed)
                indices.append(atlas.index(packed))
    tutorial['score_tiles']=[v for tile in atlas for v in tile]
    return dict(quad_indices=indices,added_tiles=len(atlas)-before)
