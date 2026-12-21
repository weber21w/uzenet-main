"""Reuse the shared real TLS/UDP test for two-seat, game-selected input widths.

The upstream four-seat scenario remains unmodified. Its socket, certificate,
snapshot, loss and duplicate checks run here with the two-seat reply format.
"""
import os
import sys
from test_uzenet import FIRMWARE

sys.path.insert(0,str(FIRMWARE/'tests'))
path=FIRMWARE/'tests/test_dropin_four_e2e.py'
source=path.read_text()
changes={
    'width=3':'width=int(os.environ.get("COTD_TEST_WIDTH","2"))',
    'range(4)]':'range(2)]',
    'tags=[0]*4':'tags=[0]*2',
    'connect(3)':'connect(1)',
    "b'DOOM4NET'":"b'CATACMB1'",
    'bytes([1,4,16|width])':'bytes([1,2,16|width])',
    'bytes((4-count)*width)':'bytes((2-count)*width)',
    'bytes([1,1,3])':'bytes([1,1,width])',
    'range(1,4)':'range(1,2)',
    'bytes([1 if i==0 else 2,mask])':'bytes([1 if i==0 else 2])',
    'solo CPU slots, three successive late joins':'solo start, two-seat late join',
    'four-player wide lockstep':'two-player game-selected-width lockstep',
}
for before,after in changes.items():
    assert before in source,before
    source=source.replace(before,after)
exec(compile(source,str(path),'exec'),{'__file__':str(path),'__name__':'__main__'})
