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
