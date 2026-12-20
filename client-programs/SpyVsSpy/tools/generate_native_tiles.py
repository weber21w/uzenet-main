#!/usr/bin/env python3
"""Compress the ROM-derived tile directory, freeing resident space for RAM blits.

The original 2048-entry directory is reproduced exactly by two flash lookups.
The native renderer differs only at that lookup; maps/art/palette IDs are intact.
"""
import json
from hashlib import sha256
from pathlib import Path
from rom import ROOT,write_if_changed


def generate():
    d=ROOT/'data/native-tiles';original=(ROOT/'data/mode13/rom-keys.bin').read_bytes()
    vectors=list(dict.fromkeys(original[i:i+4] for i in range(0,len(original),4)))
    assert len(vectors)<=256
    index=bytes(vectors.index(original[i:i+4]) for i in range(0,len(original),4))
    values=b''.join(vectors)
    assert b''.join(values[i*4:i*4+4] for i in index)==original
    write_if_changed(d/'key-groups.bin',index);write_if_changed(d/'key-values.bin',values)
    source=ROOT/'src/mode13_render.S';text=source.read_text()
    text=text.replace('.Lkeys: .incbin "../data/mode13/rom-keys.bin"','.Lkeys: .incbin "../data/native-tiles/key-groups.bin"\n.Lkey_values: .incbin "../data/native-tiles/key-values.bin"')
    begin=text.index('    ldi r30,lo8(.Lkeys)',text.index('spy_m13_find_rom:'))
    end=text.index('    cpi r16,255',begin)
    text=text[:begin]+'''    mov r18,r8
    andi r18,3
    movw r30,r8
    lsr r31
    ror r30
    lsr r31
    ror r30
    ldi r20,lo8(.Lkeys)
    ldi r21,hi8(.Lkeys)
    add r30,r20
    adc r31,r21
    lpm r16,Z
    mov r30,r16
    clr r31
    lsl r30
    rol r31
    lsl r30
    rol r31
    add r30,r18
    adc r31,r1
    ldi r20,lo8(.Lkey_values)
    ldi r21,hi8(.Lkey_values)
    add r30,r20
    adc r31,r21
    lpm r16,Z
'''+text[end:]
    write_if_changed(d/'render.S',text)
    meta=dict(generator_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),sources={str(p.relative_to(ROOT)):sha256(p.read_bytes()).hexdigest() for p in (source,ROOT/'data/mode13/rom-keys.bin')},outputs={p.name:sha256(p.read_bytes()).hexdigest() for p in (d/'key-groups.bin',d/'key-values.bin',d/'render.S')},original_bytes=len(original),compressed_bytes=len(index)+len(values),lossless=True)
    write_if_changed(d/'manifest.json',json.dumps(meta,indent=2)+'\n')
    print('Native tile directory:',meta['compressed_bytes'],'bytes;',len(original)-len(index)-len(values),'bytes recovered')

if __name__=='__main__':generate()
