"""Refresh the assembly port's baseline from its compile-only C oracle.

Fixed stack frames use PUSH/POP in checked-in source, never masked SP stores.
Shipping still links only .S inputs; further assembly optimizations must retain
behavioral equivalence to the independent original-ROM and native models.
"""
import argparse
import re
import subprocess
from pathlib import Path
from avr_toolchain import directory
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--assets',type=Path,required=True)
p.add_argument('--install-baseline',action='store_true')
a=p.parse_args();out=R/'build/missing-mechanics/air-throws-compiler.s'
flags=['-mmcu=atmega644','-Os','-fno-ipa-sra','-ffunction-sections','-fdata-sections',
       '-I'+str(R.parents[1]/'kernel'),'-I'+str(a.assets.resolve()),'-I'+str(R/'fifo_display')]
flags += ['-DSFA2_ASM_'+x+'=1' for x in ('GAME_CORE','SEQUENCE_EXEC','COMBAT_SUPPORT','HIT_RESOLUTION','COMMANDS','THROWS')]
subprocess.run([str(Path(directory(R))/'avr-gcc'),*flags,'-S',str(R/'fifo_display/air_throws.c'),'-o',str(out)],check=True)
s=out.read_text()
grow=r'\tin r28,__SP_L__\n\tin r29,__SP_H__\n\tsbiw r28,(\d+)\n\tin __tmp_reg__,__SREG__\n\tcli\n\tout __SP_H__,r29\n\tout __SREG__,__tmp_reg__\n\tout __SP_L__,r28\n'
s,n=re.subn(grow,lambda m:'\tpush __zero_reg__\n'*int(m[1])+'\tin r28,__SP_L__\n\tin r29,__SP_H__\n',s)
shrink=r'\tadiw r28,(\d+)\n\tin __tmp_reg__,__SREG__\n\tcli\n\tout __SP_H__,r29\n\tout __SREG__,__tmp_reg__\n\tout __SP_L__,r28\n'
s,k=re.subn(shrink,lambda m:'\tpop __tmp_reg__\n'*int(m[1]),s)
s=s.replace('\trcall .\n','\tpush __zero_reg__\n\tpush __zero_reg__\n')
s=re.sub(r'^\s*\.file.*\n','',s,flags=re.M)
assert not re.search(r'\bcli\b|\bout\s+__(?:SP|SREG)|__prologue|__epilogue',s)
s='/* Compile-oracle baseline, then explicit interruptible PUSH/POP frames.\n * Source: air_throws.c. Runtime is this assembly file only. */\n'+s
(R/('fifo_display/air_throws.S' if a.install_baseline else 'build/missing-mechanics/air-throws-oracle-safe.S')).write_text(s)
print('Generated interruptible assembly',n,'fixed frame allocations',k,'exits')
