"""Exact complete-row sharing before falling back to the streaming cache plan.

When all distinct foreground row payloads fit, each is immutable for the field.
Repeated occurrences use the same pointer regardless of position or mask; each
payload already includes all eight composed pixels of every selected cell.
This is a host oracle. It does not implement the native dictionary/allocator.
"""
import struct
from direct_frame_format import OFFSETS,FOREGROUND,to_sparse
from mux_format import encode_row,receive_count,plan as streaming_plan


def shared_plan(field,capacity=1536,cache_base=0x400):
    assert capacity >= 64 and capacity % 4 == 0
    raw = to_sparse(field)
    starts = struct.unpack_from('<241H',field,OFFSETS)
    payloads = [field[FOREGROUND+starts[y]:FOREGROUND+starts[y+1]] for y in range(240)]
    unique = dict.fromkeys(p for p in payloads if p)
    size = sum(map(len,unique))
    if size > capacity:
        return dict(admitted=False,capacity=capacity,distinct_foreground_bytes=size,
            reason='Distinct complete FG rows exceed immutable cache')
    cache = bytearray((i*53+19) & 255 for i in range(capacity+35))
    cursor = 0
    for payload in unique:
        unique[payload] = cursor
        cache[cursor:cursor+len(payload)] = payload
        cursor += len(payload)
    initial = bytes(cache)
    # Echoes may overlap immutable rows, including the displayed one. They
    # write precisely the byte already present, so no live data ever changes.
    destination = cursor if cursor < capacity else 0
    offsets = struct.unpack_from('<241H',raw,64)
    rows = []
    for y,payload in enumerate(payloads):
        packet = raw[606+offsets[y]:606+offsets[y+1]]
        mask = int.from_bytes(packet[:4],'little')
        count = receive_count(mask)
        refill = initial[destination:destination+count]
        assert len(refill) == count
        read = unique[payload] if payload else 0
        rows.append(dict(y=y,read_offset=read,write_offset=destination,refill=refill,
            real_bytes=0,echo_bytes=count,stream=encode_row(packet,refill),
            header=struct.pack('<HIH',cache_base+read,mask,cache_base+destination)))
    return dict(admitted=True,rows=rows,capacity=capacity,cache_base=cache_base,
        initial=initial,final_cache=initial,refill_bytes=0,foreground_bytes=starts[-1],
        initial_foreground_bytes=size,distinct_foreground_bytes=size,distinct_foreground_rows=len(unique),
        shared_foreground_bytes=starts[-1]-size,immutable_foreground_cache=True)


def plan(field,capacity=1536,cache_base=0x400):
    result = shared_plan(field,capacity,cache_base)
    if result['admitted']:
        return result
    result = streaming_plan(field,capacity,cache_base)
    result['immutable_foreground_cache'] = False
    return result
