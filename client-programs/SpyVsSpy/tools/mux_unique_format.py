"""Reference streaming of exact shared rows, retained through their last use."""
import struct
from direct_frame_format import OFFSETS,FOREGROUND,to_sparse
from mux_format import receive_count,encode_row


def plan(field,capacity=1536,cache_base=0x400):
    raw=to_sparse(field);starts=struct.unpack_from('<241H',field,OFFSETS)
    payloads=[field[FOREGROUND+starts[y]:FOREGROUND+starts[y+1]] for y in range(240)]
    owners={};first=[];last={};alias=[]
    for y,p in enumerate(payloads):
        if not p:alias.append(y);continue
        if p not in owners:owners[p]=y;first.append(y)
        owner=owners[p];alias.append(owner);last[owner]=y
    cache=bytearray((i*53+19)&255 for i in range(capacity+35));live={};cursor=index=0
    while index<len(first):
        y=first[index];n=len(payloads[y])
        if cursor+n>capacity:break
        live[y]=dict(at=cursor,length=n,filled=n);cache[cursor:cursor+n]=payloads[y];cursor+=n;index+=1
    initial=bytes(cache);initial_bytes=cursor;pending=None;rows=[];new=0
    offsets=struct.unpack_from('<241H',raw,64)
    for y,p in enumerate(payloads):
        owner=alias[y];current=live.get(owner) if p else None
        if p and (current is None or current['filled']!=len(p)):
            return dict(admitted=False,first_missing_row=y,rows=rows,initial=initial,capacity=capacity)
        read=current['at'] if current else 0
        if p:assert cache[read:read+len(p)]==p
        if pending is None and (cursor==capacity or index<len(first) and cursor+len(payloads[first[index]])>capacity):cursor=0
        destination=cursor;refill=bytearray();stopped=False;real=0
        packet=raw[606+offsets[y]:606+offsets[y+1]];mask=int.from_bytes(packet[:4],'little')
        for slot in range(receive_count(mask)):
            address=destination+slot
            if not stopped and pending is None:
                if index==len(first):stopped=True
                else:
                    target=first[index];length=len(payloads[target])
                    if cursor+length>capacity or any(cursor<v['at']+v['length'] and v['at']<cursor+length for v in live.values()):stopped=True
                    else:pending=target;live[target]=dict(at=cursor,length=length,filled=0)
            if not stopped:
                v=live[pending];assert cursor==address==v['at']+v['filled']
                cache[address]=payloads[pending][v['filled']];v['filled']+=1;cursor+=1;real+=1
                if v['filled']==v['length']:pending=None;index+=1
            refill.append(cache[address])
        if p:assert cache[read:read+len(p)]==p
        rows.append(dict(read_offset=read,write_offset=destination,refill=bytes(refill),real_bytes=real,
            header=struct.pack('<HIH',cache_base+read,mask,cache_base+destination),stream=encode_row(packet,refill)))
        new+=real
        for key in list(live):
            if last[key]==y:del live[key]
    assert not live and pending is None and index==len(first)
    assert initial_bytes+new==sum(len(payloads[y]) for y in first)
    return dict(admitted=True,capacity=capacity,cache_base=cache_base,initial=initial,final_cache=bytes(cache),rows=rows,
        initial_foreground_bytes=initial_bytes,refill_bytes=new,foreground_bytes=starts[-1],immutable_foreground_cache=False)
