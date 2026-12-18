"""Call unmodified AVR routines through a fixture-only ICALL trampoline.

The fixture ROM has four bytes patched at a caller-selected breakpoint
(such as main or mk_presented) before loading.
Production ROM files and all tested routines remain unmodified. Callers should not resume the
interrupted C expression after using call-clobbered registers.
"""
import struct
class AvrCalls:
 def __init__(self,api,symbols):
  self.api=api;self.symbols=symbols;self.pc=api.command('READ_REGS')['pc']&0x7fff
  assert api.memory('FLASH',self.pc*2,4)==bytes([9,149,254,207])
 def call(self,name,registers=None):
  a=self.api;target=self.symbols[name]//2
  args={30:target&255,31:target>>8,1:0,**(registers or {})}
  for r,v in args.items():a.command(f'WRITE_REG R{r} {v}')
  start=a.command('READ_REGS')['cycle']
  a.command(f'RUN_TO {self.pc+1}');a.wait();result=a.command('READ_REGS')
  result['elapsed_cycles']=(result['cycle']-start)&0xffffffff
  a.command(f'RUN_TO {self.pc}');a.wait()
  return result
