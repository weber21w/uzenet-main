#!/usr/bin/env python3
"""Generate a renderer-hot direct BSP cache in AVR flash.

The canonical map remains in the external DWM1 dependency.  This cache is a
profiling option: it reproduces the FAST_HOTPATH direct node records from
the original generated map header so runtime BSP traversal performs no SPI-RAM
accesses for node x/y/direction/children.
"""
from __future__ import annotations
import argparse, re
from pathlib import Path

NUM = re.compile(r"-?(?:0x[0-9A-Fa-f]+|\d+)(?:[uUlL]+)?")

def nums(s: str):
    return [int(re.sub(r'[uUlL]+$','',x),0) for x in NUM.findall(s)]

def node_arrays(text: str):
    pat = re.compile(r'static\s+const\s+DoomNode\s+doom_nodes\s*\[[^\]]+\]\s*PROGMEM\s*=\s*\{', re.S)
    out=[]
    for m in pat.finditer(text):
        b=m.end()-1; depth=0; i=b
        while i < len(text):
            if text[i]=='{': depth += 1
            elif text[i]=='}':
                depth -= 1
                if depth==0:
                    out.append(text[b+1:i]); break
            i += 1
    return out

def macro(text: str, name: str):
    m=re.search(r'^#define\s+'+re.escape(name)+r'\s+(\d+)u?\s*$',text,re.M)
    if not m: raise SystemExit(f'missing {name}')
    return int(m.group(1))

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--input',required=True,type=Path)
    ap.add_argument('--output',required=True,type=Path)
    a=ap.parse_args(); t=a.input.read_text()
    count=macro(t,'DOOM_NODE_COUNT')
    arrs=node_arrays(t)
    if len(arrs)<2:
        raise SystemExit('expected compact and FAST_HOTPATH doom_nodes arrays')
    # Second initializer is the direct FAST_HOTPATH representation:
    # int16 x,y; int8 dx,dy; uint8 cb0,cb1,cb2.
    rows=[]
    for line in arrs[1].splitlines():
        if '{' not in line: continue
        v=nums(line)
        if v:
            if len(v)!=7: raise SystemExit(f'bad direct node row: {line.strip()}')
            rows.append(v)
    if len(rows)!=count:
        raise SystemExit(f'direct node count {len(rows)} != {count}')
    lines=[
        '/* AUTO-GENERATED direct BSP flash cache. */',
        '#ifndef DOOM_FLASH_BSP_HOT_GENERATED_H',
        '#define DOOM_FLASH_BSP_HOT_GENERATED_H',
        '#define DOOM_FLASH_BSP_HOT_AVAILABLE 1',
        'typedef struct __attribute__((packed)) {',
        '    int16_t x,y;',
        '    int8_t dx,dy;',
        '    uint8_t cb0,cb1,cb2;',
        '} DoomFlashBspNode;',
        'static const DoomFlashBspNode doom_flash_bsp_nodes[DOOM_NODE_COUNT] PROGMEM = {'
    ]
    for x,y,dx,dy,b0,b1,b2 in rows:
        lines.append(f'    {{{x},{y},{dx},{dy},{b0}u,{b1}u,{b2}u}},')
    lines += ['};','#endif','']
    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_text('\n'.join(lines))
    print(f'{a.input.name}: generated {count} direct BSP nodes ({count*9} raw bytes) -> {a.output}')
if __name__=='__main__': main()
