"""Account for linked flash by owning object, including initialized SRAM data."""
import json,re
from collections import defaultdict
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main(profile='combat'):
 out=ROOT/'default'/profile;memory=json.loads((out/'memory.json').read_text());text=(out/f'{profile}.map').read_text().split('Linker script and memory map',1)[1]
 totals=defaultdict(int);pending=None
 for line in text.splitlines():
  m=re.match(r'^ (\.[\w.]+)\s*(.*)$',line)
  if m:
   pending=m[1];rest=m[2]
  elif pending and re.match(r'^\s+0x',line):rest=line.strip()
  else:continue
  entry=re.match(r'(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\s+(.+)',rest)
  if not entry:continue
  addr=int(entry[1],16);size=int(entry[2],16);owner=entry[3];section=pending;pending=None
  if '.o' not in owner or not section.startswith(('.text','.progmem','.vectors','.init','.fini','.data','.rodata')):continue
  if not (addr<65536 or section.startswith(('.data','.rodata'))):continue
  obj=owner.replace('\\','/').rsplit('/',1)[-1]
  totals[obj]+=size
 groups=defaultdict(int)
 for obj,n in totals.items():
  if obj in ('audio.o','sound.o','gb_noise.o','registers.o','stream.o'):group='Audio: mixer, noise table, register frontend and stream'
  elif obj in ('spiram.o','pff.o','diskio.o'):group='SD filesystem and SPI drivers'
  elif obj in ('tiles.o','lookup.o'):group='Packed compositor and lookup tables'
  elif obj=='un_minimal_avr.o':group='UzeNet UART protocol transport'
  elif obj=='keyboard.o':group='Keyboard input'
  elif obj=='combat.o':group='Application: title, menus, gameplay, HUD, animation and rendering preparation'
  elif obj.startswith('uzebox'):group='Kernel, video scanout and controller support'
  else:group='AVR startup and C runtime'
  groups[group]+=n
 groups['Linker alignment and unassigned bytes']=memory['flash']-sum(groups.values())
 assert groups['Linker alignment and unassigned bytes']>=0,dict(groups)
 result=dict(memory=memory,flash_by_group=dict(groups),flash_by_object=dict(totals))
 (out/'budget.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))
if __name__=='__main__':main()
