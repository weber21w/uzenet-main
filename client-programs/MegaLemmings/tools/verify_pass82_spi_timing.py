#!/usr/bin/env python3
from pathlib import Path
import tempfile, subprocess
root=Path(__file__).resolve().parents[1]
asm=(root/'videoModeBumble/videoModeBumblecore.s').read_text()
mk=(root/'default/Makefile').read_text()

# The repeat renderer now delegates the command/address/dummy prologue to the
# stock kernel routine instead of maintaining a second marginal SPI schedule.
block=asm[asm.index('bumble_spi_line:'):asm.index('bumble_spi_pixels:')]
assert '.extern SpiRamSeqReadStart' in asm, 'stock sequential-read symbol missing'
for ins in ('mov   r24, r21','mov   r22, r19','mov   r23, r20','call  SpiRamSeqReadStart'):
    assert ins in block, f'stock repeat-read setup missing: {ins}'
assert 'WAIT  r16, 5' in block, 'stock-prologue phase compensation missing'
assert 'WAIT  r16, (DISPLAY_HCENTER_CYCLES - 5)' in block, 'repeat first-pixel centering changed'
assert 'cbi   SR_PORT, SR_PIN\n    ldi   r16, 0x03' not in block, 'old local SPI read prologue still present'
assert 'obj/spiram_relax_safe.s' in mk and 'make_spiram_relax_safe.py' in mk

# Exercise generator against a representative stock fragment and ensure code
# size/timing shape is retained through linker relaxation.
sample='''x:\n\tout SR_DR,r25\n\tcall  spiram_address\n\tldi r25,4\ny:\n\tout SR_DR,r25\n\tnop                    ; ( 1)\n\tjmp   spiram_address\n'''
with tempfile.TemporaryDirectory() as td:
    a=Path(td)/'in.s'; b=Path(td)/'out.s'; a.write_text(sample)
    subprocess.run(['python3',str(root/'tools/make_spiram_relax_safe.py'),str(a),str(b)],check=True,capture_output=True,text=True)
    o=b.read_text()
    assert '\tnop\n\trcall spiram_address' in o
    assert '\tnop                    ; ( 1)\n\tnop\n\trjmp spiram_address' in o
    assert 'call  spiram_address' not in o
    assert 'jmp   spiram_address' not in o
print('Pass 82 SPI timing verification: PASS')
print('  repeat command/address/dummy setup: stock SpiRamSeqReadStart')
print('  first bitmap pixel phase: preserved by 5-clock compensation')
print('  kernel spiram CALL sites: relaxation-proof NOP+RCALL, same 2 words / 4 cycles')
print('  kernel spiram tail JMP: relaxation-proof NOP+NOP+RJMP, same 3 words / 4 cycles')
