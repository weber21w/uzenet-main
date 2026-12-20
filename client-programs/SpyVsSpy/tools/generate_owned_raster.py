#!/usr/bin/env python3
"""Schedule fixed160-pixel AVR scanout with independent SPI row reception.
Every pixel keeps the preceding raster's6,6,5,6,6,6,5,6 clock pitch.
Thirty-two bytes are prefetched; forty-eight arrive during pixel output.
"""
from rom import ROOT,write_if_changed
import json
from pathlib import Path
from hashlib import sha256
W=[6,6,5,6,6,6,5,6]*20
outtimes=[];t=0
for w in W:outtimes.append(t);t+=w
end=t
# Pair tasks become available after even OUT. Next pair's LUT first color
# must finish before its even OUT; odd color before its odd OUT.
def schedule():
 t=0;pair=-1;tasks=[];step=0;fill=0;stream=None;last=-100;ins=[]
 def emit(op,n):
  nonlocal t
  ins.append((t,op,n));t+=n
 def slots_finish(start,ds,limit):
  for d in ds:
   while any(start<=p<start+d for p in outtimes):start+=1
   start+=d
  return start<=limit
 while t<end:
  if t in outtimes:
   p=outtimes.index(t)
   if p%2==0:
    assert not tasks,(t,p,tasks)
    pair=p//2;tasks=[('ldd r17,Y+1',2,outtimes[p+1])]
    if pair<79:
     if (pair+1)%8==0:tasks.append((f'lds r29,spy_owned_palrow+{(pair+1)//8}',2,outtimes[p+2]))
     tasks += [('ld r28,X+',2,outtimes[p+2]),('ld r16,Y',2,outtimes[p+2])]
   emit('out VIDEO,'+('r16' if p%2==0 else 'r17'),1);continue
  nxt=next((p for p in outtimes if p>t),end);gap=nxt-t
  urgent=any(not slots_finish(t+1,[d for _,d,_ in tasks[:i+1]],deadline) for i,(_,_,deadline) in enumerate(tasks))
  urgent=urgent or bool(tasks) and tasks[0][2]-t<=tasks[0][1]
  if urgent and tasks[0][1]<=gap:
   op,d,deadline=tasks.pop(0);assert t+d<=deadline,(t,deadline);emit(op,d);continue
  if stream=='in':emit('in r18,_SFR_IO_ADDR(SPDR)',1);stream='store';continue
  if stream=='store' and gap>=2 and all(slots_finish(t+2,[d for _,d,_ in tasks[:i+1]],deadline) for i,(_,_,deadline) in enumerate(tasks)):emit('st Z+,r18',2);stream=None;fill+=1;continue
  if stream is None and fill<48 and t-last>=16:
   emit('out _SFR_IO_ADDR(SPDR),r2',1);last=t-1;stream='in';continue
  if tasks and tasks[0][1]<=gap:
   op,d,deadline=tasks.pop(0);assert t+d<=deadline,(t,deadline);emit(op,d);continue
  emit('nop',1)
 assert fill==48,(fill,stream)
 return ins

def generate():
 from sparse_format import pair_tables
 encode,_=pair_tables()
 low=bytes(encode[(b&3)|((b>>2&3)<<4)] for b in range(256))
 high=bytes(encode[(b>>4&3)|((b>>6&3)<<4)] for b in range(256))
 write_if_changed(ROOT/'data/owned/background-pairs-low.bin',low)
 write_if_changed(ROOT/'data/owned/background-pairs-high.bin',high)
 rows=schedule()
 out=['/* Generated resident AVR; no game pixels or artwork. */',
 '.section .text.spy_owned_draw_line,"ax",@progbits','.global spy_owned_draw_line','spy_owned_draw_line:',
 'ldi r26,lo8(spy_owned_line)','ldi r27,hi8(spy_owned_line)',
 'ldi r30,lo8(spy_owned_line+32)','ldi r31,hi8(spy_owned_line+32)',
 'lds r29,spy_owned_palrow','ld r28,X+','ld r16,Y']
 for clock,op,cycles in rows:out.append(f'    {op} /* pixel clock{clock}, {cycles} clocks */')
 out+=['out VIDEO,r2','ret']
 path=ROOT/'data/owned/scanline.inc';write_if_changed(path,'\n'.join(out)+'\n')
 write_if_changed(ROOT/'data/owned/raster.json',json.dumps(dict(generator_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),
  output_sha256=sha256(path.read_bytes()).hexdigest(),width=160,source_x=[48,208],source_y=[8,232],pixel_clocks=end,
  prefetch_bytes=32,active_receive_bytes=48,minimum_spi_launch_spacing=16,
  schedule=[dict(clock=t,operation=op,cycles=n) for t,op,n in rows]),indent=2)+'\n')
 return path

if __name__=='__main__':print(generate())
