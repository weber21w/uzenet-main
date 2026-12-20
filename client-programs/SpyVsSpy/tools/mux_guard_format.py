"""Decode actual native guard/stream plans for verification, never runtime input."""
import struct
from check_mux_append_retained import verify
from mux_shared_format import plan
from mux_unique_format import plan as unique_plan


def actual_plan(data,field):
    verify(data,field)
    reference=unique_plan(field) if data[55]==2 else plan(field)
    cache=bytearray(data[124:1695]);initial=bytes(cache);rows=[]
    for y in range(240):
        at=1695+y*92
        read,mask,write=struct.unpack_from('<HIH',data,at)
        body=data[at+8:at+92];refill=bytearray();pos=0
        for cell in range(32):
            part=body[pos:pos+(3 if cell%2 else 2)];pos+=len(part)
            if cell%2:refill.append(part[-1])
            elif cell and mask>>cell&1:refill.append(part[0])
        refill+=body[pos:]
        destination=write-0x400
        cache[destination:destination+len(refill)]=refill
        rows.append(dict(write_offset=destination,read_offset=read-0x400,refill=bytes(refill)))
    guarded=data[55]==1
    return dict(admitted=True,immutable_foreground_cache=not data[54],rows=rows,initial=initial,final_cache=bytes(cache),
        initial_foreground_bytes=int.from_bytes(data[56:58],'little') if guarded else reference['initial_foreground_bytes'],
        refill_bytes=0 if guarded else reference['refill_bytes'])
