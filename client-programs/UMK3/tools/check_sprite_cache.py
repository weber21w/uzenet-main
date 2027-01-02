"""Read serialized wire art and captured roots from either renderer ABI."""
import struct

def shot_cache(scene):
    slots=scene.symbols.get('mk_shot_slots',5)
    stride=scene.symbols.get('mk_shot_stride',6)
    assert stride in (6,10),('Unsupported captured sprite stride',stride)
    data=scene.raw('mk_shot_draw',slots*stride)
    pictures=b''.join(data[n*stride:n*stride+6] for n in range(slots))
    if stride==10:
        roots=[struct.unpack_from('<hh',data,n*stride+6) for n in range(slots)]
        xs,ys=zip(*roots)
    else:
        xs=struct.unpack('<'+'h'*slots,scene.raw('shot_draw_x',slots*2))
        ys=struct.unpack('<'+'h'*slots,scene.raw('shot_draw_y',slots*2))
    return pictures,xs,ys


def shot_sources(scene,bank):
    """Return immutable source descriptors, validating any frozen SPI cache.

    Source picture IDs come from the presented buffer's captured clone stamps,
    independently of the renderer's cached address and mutable live actors.
    """
    pictures,xs,ys=shot_cache(scene)
    if 'mk_ice_keys' not in scene.symbols:return pictures,xs,ys
    from check_actor_cache import metadata
    from native_picture import asset_dir
    pictures=bytearray(pictures);slots=len(pictures)//6
    flags=scene.raw('shot_draw_flip',slots);front=scene.raw('walk_front',1)[0]
    assert front in (61,62)
    stamps=scene.raw('clone_stamps',24);directory=metadata(asset_dir().resolve())[1]['directory']
    ice=[0,1,*([3]*13),15]
    for slot in range(2,min(4,slots)):
        if not pictures[slot*6+5] or not flags[slot]&2:continue
        image=struct.unpack_from('<H',stamps,((front-61)*2+slot-2)*6)[0]&32767
        source,width,_,height,_=struct.unpack_from('<IBbBb',bank,directory+image*8)
        target=0x3f8000+(slot<<12)
        assert struct.unpack_from('<IBB',pictures,slot*6)==(target,width,height),'Captured clone cache descriptor differs from native source'
        expected=bytes((ice[b>>4]<<4)|ice[b&15] for b in bank[source:source+width//2*height])
        assert scene.api.memory('SPIRAM',target,len(expected))==expected,'Cached clone bytes differ from native source'
        struct.pack_into('<IBB',pictures,slot*6,source,width,height)
    return bytes(pictures),xs,ys
