"""Extract the supplied SMS defeat presentation by executing its original path."""
from pathlib import Path
from source_game import SourceGame,ROOT
OUT=ROOT/'build/death/reference'
def main():
 OUT.mkdir(parents=True,exist_ok=True)
 for supplies in (True,False):
  g=SourceGame();s=g.sms;s.cpu.clear_breakpoint(0xff00)
  g.set(0xc119,5 if supplies else 0);g.set(0xc118,5 if supplies else 0)
  s.cpu.pc=0x076d;s.cpu.sp=0xdff0;s.joy=255
  for f in range(360):
   s.run_frame()
   if f in (30,60,120,180,240,300,359):
    name=('death'if supplies else 'empty')+f'-{f}'
    s.render().save(OUT/(name+'.png'))
    (OUT/(name+'.ram')).write_bytes(s.ram);(OUT/(name+'.vram')).write_bytes(s.vram);(OUT/(name+'.cram')).write_bytes(s.cram)
    print(name,hex(s.cpu.pc),s.bank,flush=True)
if __name__=='__main__':main()
