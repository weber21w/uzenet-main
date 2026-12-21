"""Verify the source title's stable art, flashing prompt and fade sequence."""
from rom_machine import SmsProbe
from build import ROOT,BUILD
import json


def check():
    p=SmsProbe((ROOT/'assets/Golden Axe Warrior (1991)(Sega).bin').read_bytes())
    for _ in range(120):p.frame(0)
    for frame in range(500):p.frame(16 if frame<4 else 0)
    initial=bytes(p.vram[:0x3800]);palette=bytes(p.cram);base=(p.regs[2]&14)<<10
    def names():
        return [int.from_bytes(p.vram[base+2*(((y+4)%28)*32+x):base+2*(((y+4)%28)*32+x)+2],'little') for y in range(24) for x in range(32)]
    original=names();changed=set()
    for _ in range(120):
        p.frame(0)
        assert bytes(p.vram[:0x3800])==initial,'Title patterns changed during stable display'
        assert bytes(p.cram)==palette,'Title palette changed during stable display'
        assert p.vram[(p.regs[5]&126)<<7]==208,'Title sprites became active'
        changed.update(i for i,(a,b) in enumerate(zip(original,names())) if a!=b)
    assert len(changed)==18 and all(i//32==9 and 7<=i%32<=25 for i in changed),sorted(changed)
    fade=[]
    for _ in range(300):
        p.frame(0)
        colors=bytes(p.cram[:16])
        if colors!=palette[:16] and (not fade or colors!=fade[-1]):fade.append(colors)
        if colors==bytes(16):break
    assert len(fade)>=3 and fade[-1]==bytes(16),'No source fade to black'
    (BUILD/'frontend/title-source.json').write_text(json.dumps({'stable_fields':120,'animated_prompt_cells':sorted(changed),'fade_palettes':[list(c) for c in fade]},indent=2))
    print('PASS SMS title: fixed flame/art patterns, inactive sprites, 18 flashing prompt cells and palette fade to black')


if __name__=='__main__':check()
