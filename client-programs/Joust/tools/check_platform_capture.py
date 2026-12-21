"""Confirm all three nearest-DAC platform inks reach the actual video output."""
import argparse,json,subprocess
from pathlib import Path
from joust_rom_graphics import build_scenery
from mode13_palette import map_ntsc_color,rgb332_to_uzebox,BACKGROUND_DAC
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,default=ROOT/'default/native-hud');args=p.parse_args();folder=args.build_dir
symbols={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(folder/'JOUST78.elf')],text=True).splitlines() if len(v:=line.split())==3}
memory=(folder/'normal.raw.sram').read_bytes();video=(folder/'normal.raw').read_bytes()
_,rects,_,_,_=build_scenery();pixels=set((x,y) for left,top,cols,rows,_ in rects for y in range(top*8,(top+rows)*8) for x in range(left*8,(left+cols)*8))
report=[]
for name,code in (('gold',0x1A),('dark brown',0x10),('olive',0x14)):
 dac=memory[(symbols['palette']&65535)+map_ntsc_color(code)*2]
 assert dac==rgb332_to_uzebox(BACKGROUND_DAC[code])
 count=sum(video[(y+20)*2032+299+9*x]==dac for x,y in pixels)
 assert count>0,(name,dac)
 report.append(dict(ink=name,rom_code=f'{code:02X}',uzebox_dac=dac,captured_platform_pixels=count,nearest_dac=True))
assert len({v['uzebox_dac'] for v in report})==3
out=dict(reference='Actual AVR-emulated DAC samples in platform rectangles',platform_inks=report,missing_inks=0)
(ROOT/'generated/platform-capture-colours.json').write_text(json.dumps(out,indent=2)+'\n');print(json.dumps(out,indent=2))
