"""Strict RPK2 reader shared by inspection and validation tools."""
import struct
from PIL import Image
from room_assets import rgb555

SECTIONS=('background','tilemap','attributes','palettes_rgb555','palettes_dac',
          'physical','visual_objects','sprites_4bpp','entities','warps','animation')


def read_pack(data):
    if len(data)<128:
        raise ValueError('Truncated room header')
    magic,total,tiles,entities,warps,count=struct.unpack_from('<4sIHHHH',data)
    if magic!=b'RPK2' or total!=len(data) or count!=len(SECTIONS):
        raise ValueError('Invalid RPK2 header')
    parts={}; end=128
    for i,name in enumerate(SECTIONS):
        start,size=struct.unpack_from('<II',data,16+8*i)
        if start!=end or start+size>len(data):
            raise ValueError('Invalid section bounds: '+name)
        parts[name]=data[start:start+size]; end=start+size
    if end!=len(data):
        raise ValueError('Trailing room data')
    expected=(tiles*16,640,320,128,64,80,80,4096,entities*3,warps*5)
    if any(len(parts[k])!=n for k,n in zip(SECTIONS,expected)):
        raise ValueError('Invalid section size')
    refs=list(struct.unpack('<320H',parts['tilemap']))
    if any(r%16 or r>=tiles*16 for r in refs):
        raise ValueError('Invalid tile reference')
    if any(a&~0x87 for a in parts['attributes']):
        raise ValueError('Unresolved tile attribute')
    anim=parts['animation']
    if len(anim)<12:
        raise ValueError('Truncated animation')
    period,loop,event_count,affected,maximum,verified=struct.unpack_from('<6H',anim)
    if not 0<=loop<period<=512 or period-loop>256 or affected>320:
        raise ValueError('Invalid animation header')
    offset=12; events=[]; previous=-1
    for _ in range(event_count):
        if offset+4>len(anim):
            raise ValueError('Truncated animation event')
        frame,n=struct.unpack_from('<HH',anim,offset); offset+=4
        if not previous<frame<period or n>maximum or offset+4*n>len(anim):
            raise ValueError('Invalid animation event')
        patches=[struct.unpack_from('<HH',anim,offset+i*4) for i in range(n)]
        if len({c for c,_ in patches})!=n or any(c>=320 or p%16 or p>=tiles*16 for c,p in patches):
            raise ValueError('Invalid animation patch')
        events.append((frame,patches)); previous=frame; offset+=n*4
    if offset!=len(anim):
        raise ValueError('Trailing animation data')
    return dict(parts=parts,refs=refs,events=events,tiles=tiles,entities=entities,warps=warps,
                source_frames=period,loop_frame=loop)


def render_pack(pack, frame=0):
    if frame>=pack['source_frames']:
        frame=pack['loop_frame']+(frame-pack['loop_frame'])%(pack['source_frames']-pack['loop_frame'])
    refs=pack['refs'].copy()
    for when,patches in pack['events']:
        if when>frame:
            break
        for cell,ref in patches:
            refs[cell]=ref
    parts=pack['parts']; palette=rgb555(parts['palettes_rgb555'][:64])
    output=Image.new('RGB',(160,128))
    for cell,ref in enumerate(refs):
        raw=parts['background'][ref:ref+16]
        colors=[(v>>shift)&3 for v in raw for shift in (6,4,2,0)]
        p=(parts['attributes'][cell]&7)*4
        patch=Image.new('RGB',(8,8)); patch.putdata([palette[p+c] for c in colors])
        output.paste(patch,(cell%20*8,cell//20*8))
    return output
