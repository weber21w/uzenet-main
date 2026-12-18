"""Lossless 2bpp/4bpp cell encoding for the source's sprite-admission geometry.

Identities 0..3 are universal/selected BG colors, 4..15 are the twelve
nontransparent source sprite-palette entries. A LUT page selects one BG
palette; foreground identities keep the same meaning in every page.
"""
import json


def pair_tables():
    def walk(edges):
        stack=[0];reverse=[]
        while stack:
            node=stack[-1]
            if edges[node]:stack.append(edges[node].pop())
            else:reverse.append(stack.pop())
        path=list(reversed(reverse));assert path[0]==path[-1]==0
        return path
    bg=walk([list(range(4)) for _ in range(4)])
    rest=walk([[b for b in range(16) if a>=4 or b>=4] for a in range(16)])
    vertices=bytes(bg+rest[1:])
    encode={(a|b<<4):i for i,(a,b) in enumerate(zip(vertices,vertices[1:]))}
    assert len(vertices)==257 and len(encode)==256
    assert all(encode[a|b<<4]<16 for a in range(4) for b in range(4))
    return bytes(encode[i] for i in range(256)),vertices


def assets():
    encode,vertices=pair_tables()
    palette_indices=bytes((p*4+i if i else 0) if i<4 else 17+((i-4)//3)*4+(i-4)%3
                          for p in range(4) for i in range(16))
    return {'sparse/pair-encode.bin':encode,'sparse/pair-vertices.bin':vertices,
        'sparse/palette-indices.bin':palette_indices,
        'sparse/metadata.json':(json.dumps(dict(
            kind='Deterministic encoding tables; no captured or redrawn game asset',
            identities='0 universal; 1..3 selected BG palette; 4..15 all twelve nontransparent sprite entries',
            background_prefix_pairs=16,ordered_pairs=256,lut_pages=4,lut_bytes=1025,
            mask='32 little-endian cell-mode bits; 1=4bpp',background_cell_bytes=2,composite_cell_bytes=4,
            maximum_4bpp_cells_per_line=16,maximum_encoded_line_bytes=100,
            scope='Encoding only; does not establish a raster or field deadline'),indent=2)+'\n').encode()}


def unpack(data):
    """Return exactly 256 identity values; enforce canonical encoded length."""
    _,vertices=pair_tables();mask=int.from_bytes(data[:4],'little');offset=4;pixels=bytearray()
    for cell in range(32):
        if mask>>cell&1:
            pairs=data[offset:offset+4];offset+=4
        else:
            pairs=bytes(v for b in data[offset:offset+2] for v in (b&15,b>>4));offset+=2
        for code in pairs:pixels.extend(vertices[code:code+2])
    assert offset==len(data) and len(pixels)==256
    return bytes(pixels)
