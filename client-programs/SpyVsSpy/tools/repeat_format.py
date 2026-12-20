"""Lossless repeat packet reference, independent of the AVR encoder loops."""
from sparse_format import unpack,pair_tables


def encode(raw,palettes):
    pixels=unpack(raw);mask=int.from_bytes(raw[:4],'little');repeat=0;saved=0
    for cell in range(1,32):
        if pixels[cell*8:cell*8+8]==pixels[cell*8-8:cell*8] and palettes[cell//2]==palettes[(cell-1)//2]:
            repeat|=1<<cell;saved+=4 if mask>>cell&1 else 2
    if saved<=8:return raw
    result=bytearray(b'\xff'*4+raw[:4]+repeat.to_bytes(4,'little'));cursor=4
    for cell in range(32):
        size=4 if mask>>cell&1 else 2
        if not(repeat>>cell&1):result+=raw[cursor:cursor+size]
        cursor+=size
    assert cursor==len(raw) and len(result)<len(raw)
    return bytes(result)


def expand(packet):
    if packet[:4]!=b'\xff'*4:return packet
    assert len(packet)>=12
    mask=int.from_bytes(packet[4:8],'little');repeat=int.from_bytes(packet[8:12],'little');assert not repeat&1
    result=bytearray(packet[4:8]);cursor=12;previous=None;encode,_=pair_tables()
    for cell in range(32):
        full=bool(mask>>cell&1);size=4 if full else 2
        if repeat>>cell&1:
            assert previous is not None
            pairs=bytes(encode[a|b<<4] for a,b in zip(previous[::2],previous[1::2]))
            if full:result+=pairs
            else:
                assert all(v<16 for v in pairs)
                result+=bytes([pairs[0]|pairs[1]<<4,pairs[2]|pairs[3]<<4])
        else:
            chunk=packet[cursor:cursor+size];assert len(chunk)==size;cursor+=size
            # Put this cell into an otherwise zero row for the independent
            # legacy decoder. Only its first eight identities are retained.
            previous=unpack((int(full)).to_bytes(4,'little')+chunk+bytes(62))[:8]
            result+=chunk
    assert cursor==len(packet)
    return bytes(result)
