"""Native hit-region boundary cases, original coordinates and scrolling wrap."""
import hashlib,json,subprocess
from avr_spi_model import AVR
from scenery_regions import REGIONS
from check import OUT

def main():
 elf=OUT/'OPWOLF.elf';cpu=AVR(elf)
 program=(OUT/'OPWOLF.bin').read_bytes();cpu.flash[:len(program)]=program
 assert (OUT/'OPWOLF.UZE').read_bytes()[512:512+len(program)]==program
 symbols={p[2]:int(p[0],16)&65535 for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines()if len(p:=line.split())==3}
 base=symbols['wolf_game'];pending=symbols['wolf_scenery_pending'];cases=0
 for stage,x,y,w,h,kind in REGIONS:
  for worldx in (x-8,x,x+w-1,x+w):
   for aimy in (max(0,y-1),y,y+h-1,min(143,y+h)):
    for radius in (0,12):
     wx=worldx%1024;camera=(wx-120)&65535
     cpu.mem[base+0x103:base+0x105]=camera.to_bytes(2,'little')
     cpu.mem[base+0x102]=stage;cpu.mem[base+0x1a2]=aimy;cpu.mem[base+0x1a3]=120
     cpu.mem[pending:pending+4]=bytes(4);cpu.r[24]=radius
     cpu.run(symbols['WolfSceneryShot'],-1)
     expected=0;r=2 if radius else 0
     for i,(s,xx,yy,ww,hh,k)in enumerate(REGIONS):
      if s==stage and ((wx//8-xx//8+r)%128)<ww//8+2*r and ((aimy//8-yy//8+r)%256)<hh//8+2*r:expected|=1<<i
     actual=int.from_bytes(cpu.mem[pending:pending+4],'little')
     assert actual==expected,(stage,wx,aimy,radius,hex(expected),hex(actual))
     assert cpu.r[1]==0
     cases+=1
 cpu.mem[base+0x5a]=1;cpu.mem[pending:pending+4]=bytes(4);cpu.run(symbols['WolfSceneryShot'],-1)
 assert not any(cpu.mem[pending:pending+4]),'Stationary ambush used normal-mission damage regions'
 report={'status':'passed','cases':cases,'regions':len(REGIONS),'world_coordinate_wrap':True,'ambush_excluded':True,
 'uze_sha256':hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest()}
 (OUT/'scenery-geometry-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
if __name__=='__main__':main()
