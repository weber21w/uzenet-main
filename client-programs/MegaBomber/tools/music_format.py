"""Decode and losslessly pack the game's one-byte-delta MIDI streams."""
from collections import OrderedDict
from itertools import permutations
from typing import NamedTuple


class Event(NamedTuple):
    frame: int
    payload: bytes
    data_offset: int


def events(raw):
    pos=1;frame=0;status=None
    while pos<len(raw):
        first=raw[pos]
        if first&128:
            pos+=1
            current=first
            if current!=255:status=current
        else:
            assert status is not None,'running status before an explicit event'
            current=status
        data=pos
        if current==255:
            kind=raw[pos];pos+=1;status=None
            if kind==47:
                assert pos==len(raw)
                yield Event(frame,b'\xff\x2f',data)
                return
            assert kind==6
            size=raw[pos];pos+=1+size
        else:
            assert current&240 in(144,176,192) and current&15<5
            pos+=1 if current&240==192 else 2
        yield Event(frame,bytes([current])+bytes(raw[data:pos]),data)
        assert pos<len(raw),'missing event delta'
        frame+=raw[pos];pos+=1


def pack(raw):
    """Minimize note-status bytes while preserving every per-channel event.

    Simultaneous channel groups commute. Dynamic programming chooses their
    order across frame boundaries, including which channel finishes a frame.
    The runtime format and decoder are unchanged; markers remain barriers.
    """
    original=list(events(raw));batch=[];states={None:(0,None)}
    def flush():
        nonlocal states
        if not batch:return
        channels=OrderedDict()
        for event in batch:channels.setdefault(event.payload[0]&15,[]).append(event)
        following={}
        for order in permutations(channels):
            rows=[event for channel in order for event in channels[channel]]
            for previous,(cost,node)in states.items():
                last=previous;size=cost
                for event in rows:
                    status=event.payload[0]
                    size+=len(event.payload)+1-(status==last and status&240==144)
                    last=status
                if last not in following or size<following[last][0]:
                    following[last]=(size,(node,rows))
        states=following
        batch.clear()
    for event in original:
        if batch and batch[-1].frame!=event.frame:flush()
        if event.payload[0]==255:
            flush()
            cost,node=min(states.values(),key=lambda state:state[0])
            size=len(event.payload)+(event.payload!=b'\xff\x2f')
            states={None:(cost+size,(node,[event]))}
        else:batch.append(event)
    flush()
    cost,node=min(states.values(),key=lambda state:state[0])
    chunks=[]
    while node is not None:
        node,rows=node;chunks.append(rows)
    ordered=[event for rows in reversed(chunks)for event in rows]
    out=bytearray([raw[0]]);last=None
    for i,event in enumerate(ordered):
        payload=event.payload;status=payload[0]
        # The compact AVR build only needs note running status. Keep control
        # and program events explicit so their fallback decoder is unnecessary.
        out.extend(payload[1:]if status==last and status&240==144 else payload)
        last=None if status==255 else status
        if payload==b'\xff\x2f':continue
        delta=ordered[i+1].frame-event.frame if i+1<len(ordered)else 0
        assert 0<=delta<=255
        out.append(delta)
    packed=bytes(out)
    assert len(packed)==cost+1
    decoded=list(events(packed))
    # Every per-channel event, including same-frame retriggers, must survive.
    for channel in range(5):
        select=lambda rows:[(e.frame,e.payload)for e in rows if e.payload[0]!=255 and e.payload[0]&15==channel]
        assert select(original)==select(decoded)
    markers=lambda rows:[(e.frame,e.payload)for e in rows if e.payload[0]==255]
    assert markers(original)==markers(decoded)
    return packed
