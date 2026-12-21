"""Transpose existing exact decoder tables into aligned byte-indexed planes."""
import re
from pathlib import Path
R=Path(__file__).resolve().parents[1];D=R/'fifo_display/mixer/generated'
out=[]
for name,bits in [('music',4),('aux',2)]:
 values=[]
 for line in (D/f'spiram_adpcm4_{name}_lut.inc').read_text().splitlines():
  if '.byte' in line:values.extend(map(int,line.split('.byte')[1].split('/*')[0].strip().split(',')))
 assert len(values)==(512 if bits==4 else 720)
 for field in range(2):
  label=f'audio_{name}_{"next" if field else "delta"}'
  size=256 if bits==4 else 512
  # Keep the final 360-byte plane in its own byte-aligned input section.
  # This avoids GAS's 152-byte trailing alignment pad without rewriting an
  # object section (which would discard relocations in foreground helpers).
  section='.progmem.sfa_aux_tail' if name=='aux' and field==1 else '.progmem.data'
  out += [f'.section {section},"a",@progbits']
  if not(name=='aux' and field==1):out.append(f'.balign {size}')
  out += [f'.global {label}',label+':']
  plane=[v<<(4 if bits==4 else 1) if field else v for v in values[field::2]]
  # The final plane has no following aligned lookup. Its 360 reachable entries
  # need no 152-byte tail; indexed addresses and every decoder value stay fixed.
  if name=='music':plane += [0]*(size-len(plane))
  for i in range(0,len(plane),16):out.append('.byte '+','.join(map(str,plane[i:i+16])))
  if name=='aux' and field==0:out.append('#include "../../combat_aux_padding.inc"')
(D/'three_luts.inc').write_text('\n'.join(out)+'\n')
