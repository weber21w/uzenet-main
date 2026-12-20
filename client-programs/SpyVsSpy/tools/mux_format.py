"""Reference transport and cache-credit planning for the multiplexed raster.

Planning is host analysis, not the final AVR field producer. Cache rows remain
contiguous; unused refill slots echo their existing cache byte, so fixed SPI
writes preserve any occupied destination. The caller must reject a failed plan.
"""
import struct
from direct_frame_format import OFFSETS,FOREGROUND,to_sparse


def receive_count(mask):
    return 20+(mask & 0x55555554).bit_count()


def encode_row(packet,refill):
    mask = int.from_bytes(packet[:4],'little')
    assert mask.bit_count() <= 16 and len(packet) == 68+2*mask.bit_count()
    assert len(refill) == receive_count(mask)
    output = bytearray()
    at = 4
    next_refill = iter(refill)
    for cell in range(32):
        fg = mask >> cell & 1
        count = 4 if fg else 2
        pixels = packet[at:at+count]
        at += count
        if cell == 0:
            output += bytes(2) if fg else pixels
        elif cell % 2:
            output += (bytes(2) if fg else pixels)+bytes([next(next_refill)])
        elif fg:
            output += bytes([next(next_refill),0])
        else:
            output += pixels
    output += bytes(next(next_refill) for _ in range(4))
    assert at == len(packet) and len(output) == 84 and next(next_refill,None) is None
    return bytes(output)


def plan(field,capacity=1024,cache_base=0x400):
    assert capacity >= 64 and capacity % 4 == 0
    raw = to_sparse(field)
    offsets = struct.unpack_from('<241H',field,OFFSETS)
    row_offsets = struct.unpack_from('<241H',raw,64)
    payloads = [field[FOREGROUND+offsets[y]:FOREGROUND+offsets[y+1]] for y in range(240)]
    work = [y for y in range(240) if payloads[y]]
    cache = bytearray((i*53+19) & 255 for i in range(capacity+35))
    live = {}
    cursor = index = 0
    while index < len(work):
        y = work[index]
        count = len(payloads[y])
        if cursor+count > capacity:
            break
        live[y] = dict(at=cursor,length=count,filled=count)
        cache[cursor:cursor+count] = payloads[y]
        cursor += count
        index += 1
    initial = bytes(cache)
    initial_bytes = cursor
    pending = None
    rows = []
    new_bytes = 0
    for y in range(240):
        current = live.get(y)
        if payloads[y] and (current is None or current['filled'] != len(payloads[y])):
            return dict(admitted=False,first_missing_row=y,rows=rows,capacity=capacity,initial=initial,
                cache_base=cache_base,
                missing_bytes=len(payloads[y])-(current['filled'] if current else 0))
        read_at = current['at'] if current else 0
        if current:
            assert cache[read_at:read_at+current['length']] == payloads[y]
        if pending is None and (cursor == capacity or
                index < len(work) and cursor+len(payloads[work[index]]) > capacity):
            cursor = 0
        destination = cursor
        packet = raw[606+row_offsets[y]:606+row_offsets[y+1]]
        mask = int.from_bytes(packet[:4],'little')
        count = receive_count(mask)
        refill = bytearray()
        stopped = False
        real = 0
        for slot in range(count):
            address = destination+slot
            assert address < len(cache)
            if not stopped and pending is None:
                if index == len(work):
                    stopped = True
                else:
                    target = work[index]
                    length = len(payloads[target])
                    if cursor+length > capacity or any(
                            cursor < p['at']+p['length'] and p['at'] < cursor+length for p in live.values()):
                        stopped = True
                    else:
                        pending = target
                        live[target] = dict(at=cursor,length=length,filled=0)
            if not stopped:
                p = live[pending]
                assert cursor == address == p['at']+p['filled']
                cache[address] = payloads[pending][p['filled']]
                p['filled'] += 1
                cursor += 1
                real += 1
                if p['filled'] == p['length']:
                    pending = None
                    index += 1
            refill.append(cache[address])
        if current:
            assert cache[read_at:read_at+current['length']] == payloads[y], 'Never overwrite the displayed row'
        rows.append(dict(y=y,read_offset=read_at,write_offset=destination,refill=bytes(refill),
            real_bytes=real,echo_bytes=count-real,stream=encode_row(packet,refill),
            header=struct.pack('<HIH',cache_base+read_at,mask,cache_base+destination)))
        new_bytes += real
        live.pop(y,None)
    assert not live and pending is None and index == len(work)
    assert new_bytes+initial_bytes == offsets[-1]
    return dict(admitted=True,rows=rows,capacity=capacity,cache_base=cache_base,initial=initial,refill_bytes=new_bytes,
        foreground_bytes=offsets[-1],initial_foreground_bytes=initial_bytes,final_cache=bytes(cache))
