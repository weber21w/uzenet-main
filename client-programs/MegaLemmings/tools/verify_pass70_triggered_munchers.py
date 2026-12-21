#!/usr/bin/env python3
from pathlib import Path
from tempfile import TemporaryDirectory
import importlib.util, struct, sys
from PIL import Image

root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'tools'))
import lix_source as lx
import build_level_pack as bp

def need(ok,msg):
    if not ok: raise SystemExit('FAIL: '+msg)

def make_grid(path,fw=16,fh=20,xfs=4,yfs=2):
    # Lix Cutbit grid: one-pixel magenta border/separator around every frame.
    im=Image.new('RGB',(1+xfs*(fw+1),1+yfs*(fh+1)),lx.MAGENTA)
    for fy in range(yfs):
        for fx in range(xfs):
            ox=1+fx*(fw+1); oy=1+fy*(fh+1)
            for y in range(fh):
                for x in range(fw):
                    im.putpixel((ox+x,oy+y),(20+fx*20,180-fy*30,60+y%8))
    path.parent.mkdir(parents=True,exist_ok=True)
    im.save(path)

with TemporaryDirectory() as td:
    lr=Path(td)
    png=lr/'images/test/munch.T.png'
    make_grid(png)
    # Plain .T stays a Muncher; any FLING_* definition is deliberately excluded.
    need(not lx.triggered_gadget_is_flinger(lr,'test/munch.T'),'plain .T misclassified as flinger')
    need(lx.triggered_gadget_cooldown(lr,'test/munch.T')==4,'eating animation cooldown should equal second-row frame count')
    rect=lx.hazard_trigger_rect(lr,'test/munch.T',16,20)
    need(rect==(6,13,4,6,3),f'default Muncher trigger geometry {rect}')

    level=lr/'levels/test.txt'
    level.parent.mkdir(parents=True,exist_ok=True)
    level.write_text('$ENGLISH Trap Test\n#SIZE_X 80\n#SIZE_Y 60\n:test/munch.T: 20 10\n')
    parsed=lx.parse_level(level)
    out=lx.render_level(lr,level,parsed)
    hazard=out[5]
    vals=set(hazard.getdata())
    need(3 in vals and 1 not in vals and 2 not in vals,'Muncher trigger did not survive half-scale render as code 3')
    traps=lx.lethal_trigger_records(lr,parsed[5],out[9],out[7],out[8],False,False)
    need(traps==[(14,13,4)],f'compact Muncher record {traps}')
    blob=bp.gadget_blob([],[],traps)
    need(blob[:8]==b'GR34'+bytes((0,0,2,1)),'v2 gadget header')
    need(struct.unpack_from('<HBBH',blob,8)==(14,13,4,0xffff),'v2 trap record/sentinel')
    need(bp.gadget_blob([],[],())[:8]==b'GR34'+bytes((0,0,1,0)),'trap-free v1 compatibility')

    (lr/'images/test/munch.T.txt').write_text('#FLING_NONPERMANENT\n#FLING_X 7\n')
    need(lx.triggered_gadget_is_flinger(lr,'test/munch.T'),'Catapult/Steam directive not excluded')
    need(lx.unsupported_triggered_gadgets(lr,parsed[5]),'flinger curation did not reject level')

# Source-level guards for the runtime path and expansion-capacity fix.
world=(root/'world.c').read_text()
levels_h=(root/'levels.h').read_text()
levels_c=(root/'levels.c').read_text()
game=(root/'game.c').read_text()
need('World_TrapAt(u16 x,u16 y,u16 tick)' in world,'runtime Muncher/cooldown entry point missing')
need("lastFed!=0xffffu" in world and 'bestAddr+4u' in world,'per-trap cooldown is not resident/mutable')
need('World_TrapAt((u16)l->x,(u16)l->y,replayTick)' in game,'physics does not feed Munchers')
need('#define LEVEL_SELECTOR_CACHE_ENTRY_SIZE (LEVEL_SELECTOR_TIME_CACHE_OFFSET+2u)' in levels_h,'compact selector entry missing')
need('singleCount*LEVEL_SELECTOR_CACHE_ENTRY_SIZE' in levels_c,'selector capacity still tied to 258-byte disk entries')
need(bp.MAX_SELECTOR_SOLOS>=591 and bp.MAX_SELECTOR_SOLOS==609,'selector cache cannot hold projected trap-expanded pack')

print('PASS: Pass 70 Munchers: source trigger geometry, reflected-safe compact records, per-occurrence cooldown, flinger exclusion, v1 compatibility, and 609-level selector capacity')
