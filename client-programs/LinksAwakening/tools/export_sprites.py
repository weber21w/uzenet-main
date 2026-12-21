"""Reuse the validated room/sprite fixture for the live scanout experiment."""
import json
from export_tilebench import export, OUT as SOURCE
from pathlib import Path
OUT=Path(__file__).resolve().parents[1]/'default/sprites'
def generate():
    export();OUT.mkdir(parents=True,exist_ok=True)
    (OUT/'BENCH.DAT').write_bytes((SOURCE/'BENCH.DAT').read_bytes())
    fixture=json.loads((SOURCE/'fixture.json').read_text())
    header=(SOURCE/'fixture.h').read_text()
    header+='static const u8 link_palette[4] PROGMEM={'+','.join(map(str,fixture['palette']))+'};\n'
    colors=[];masks=[]
    for b in range(256):
        a=b>>4;c=b&15
        colors.append(((a+4)<<4 if a else 0)|(c+4 if c else 0))
        masks.append((0 if a else 240)|(0 if c else 15))
    # Only native GB indices 0..3 occur; retain byte-sized unused entries.
    asm='.section .progmem.data,"a",@progbits\n.balign 256\n.global sprite_colors\nsprite_colors:\n'
    for values in (colors,masks):
        for i in range(0,256,16):asm+=' .byte '+','.join(str(c&255) for c in values[i:i+16])+'\n'
    (OUT/'lookup.s').write_text(asm)
    (OUT/'fixture.h').write_text(header)
    (OUT/'fixture.json').write_text(json.dumps(fixture,indent=2))
if __name__=='__main__':generate()
