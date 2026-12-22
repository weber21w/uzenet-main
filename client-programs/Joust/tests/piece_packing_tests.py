"""Synthetic independent checks for compensated source shifts and metrics."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from compare_piece_packing import paint,policy_offsets,row_work,shifted
assert row_work((1,)*8,0,0)[-1]==115
assert row_work((1,)*8,0,1)[-1]==119
assert row_work((15,)*8,3,1)==(0,)*7
# A 14-pixel disc centered in a nominal 16x16 image, partitioned into four cells.
image=[1 if (x-7.5)**2+(y-7.5)**2<=49 else 15 for y in range(16) for x in range(16)]
tiles=[tuple(image[(cy+y)*16+cx+x] for y in range(8) for x in range(8)) for cy in (0,8) for cx in (0,8)]
banks=[tiles];frame=dict(bank=0,width=16,height=16,cells=[(n,(n&1)*8,(n>>1)*8) for n in range(4)])
packed=policy_offsets(banks,[frame],'inward')
assert list(packed.values())==[(-1,-1),(1,-1),(-1,1),(1,1)]
nominal_saved=0
for flip in (0,1):
 for y in range(8):
  for x in range(8):
   before,old=paint(frame,banks,{},x,y,flip);after,new=paint(frame,banks,packed,x,y,flip)
   assert before==after
   for key in ('unique_ram_cells','destination_visits','span_calls','partial_pairs','full_pairs'):assert old[key]==new[key]
   nominal_saved+=old['nominal_rectangle_cells']-new['nominal_rectangle_cells']
assert nominal_saved>0
assert shifted((15,)*64,0,0)==(15,)*64
print('128 centered-disc alignments/flips: pixels and real RAM cells identical; nominal rectangle cells reduced')
