"""Manual development import. No C game runtime enters the cartridge build."""
from pathlib import Path
import subprocess
from scenery_regions import generate,REGIONS
assert len(REGIONS)==32, "Update native shot loop bound when changing region count"
ROOT=Path(__file__).resolve().parents[1]
(ROOT/'build/port').mkdir(parents=True,exist_ok=True)
generate(ROOT/'build/port/scenery_regions.h')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-mcall-prologues','-ffunction-sections','-fdata-sections',
 '-I'+str(ROOT.parents[1]/'kernel'),'-I'+str(ROOT/'src'),'-I'+str(ROOT/'build/port'),
 '-S',str(ROOT/'src/scenery.c'),'-o',str(ROOT/'src/asm/scenery.s')],check=True)

path=ROOT/'src/asm/scenery.s'
text=path.read_text()
a=text.index('\t.section\t.text.WolfSceneryShot')
b=text.index('\t.section\t.text.WolfSceneryDraw',a)
text=text[:a]+(ROOT/'src/asm/scenery/shot.inc').read_text()+'\n'+text[b:]
path.write_text(text)
