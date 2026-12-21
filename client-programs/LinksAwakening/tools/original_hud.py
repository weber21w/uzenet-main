"""HUD pixel oracle: run DX's item, health and money draw-command routines."""
import sys
from pathlib import Path
from room_assets import AssetGB, pixels
from export_ladx import SRC, dac, rgb_values
sys.path.insert(0,str(SRC.parent/'tools'))
from lib.background_coder import BackgroundCoder

def render(health=6, money=0, shield=False, sword=False):
    rom=(SRC.parent.parent/'assets/linksawakening.gbc').read_bytes()
    g=AssetGB(rom)
    g.mem[0xfffe]=1
    g.push(0xffff);g.run(0x2bcf,limit=100000)
    folder=SRC/'data/backgrounds'
    tilemap=BackgroundCoder.decode((folder/'inventory.tilemap.encoded').read_bytes(),32)
    attrs=BackgroundCoder.decode((folder/'inventory.attrmap.encoded').read_bytes(),32)
    g.mem[0xfffe]=0 # The color command routine is separate; base attrs already match.
    g.mem[0xdb00]=4 if shield else 0;g.mem[0xdb01]=1 if sword else 0
    g.mem[0xdb44]=g.mem[0xdb4e]=1 # sword and shield levels
    g.r[0]=0;g.r[1]=1;g.r[3]=255
    g.bank=0x20;g.push(0xffff);g.run(0x5c9c,limit=10000)
    g.mem[0xdb5a]=health*4;g.mem[0xdb5b]=3
    g.bank=2;g.push(0xffff);g.run(0x6414,limit=10000)
    g.mem[0xdb5d]=money//100;g.mem[0xdb5e]=(money//10%10)*16+money%10
    g.push(0xffff);g.run(0x62ce,limit=10000)
    commands=g.mem[0xd601:0xd601+g.mem[0xd600]]
    offset=0
    while offset<len(commands):
        address=(commands[offset]<<8|commands[offset+1])-0x9c00
        count=commands[offset+2]+1
        tilemap[address:address+count]=commands[offset+3:offset+3+count]
        offset+=3+count
    colors=[dac(c) for c in rgb_values((SRC/'data/palettes/inventory.asm').read_text())[:32]]
    result=[]
    for y in range(16):
        for x in range(160):
            cell=y//8*32+x//8;n=tilemap[cell]
            address=0x1000+(n if n<128 else n-256)*16
            result.append(colors[(attrs[cell]&7)*4+pixels(g.vram[0][address:address+16])[y%8*8+x%8]])
    return result

