import re,unittest
from pathlib import Path
from timer_bits import pack

class TimerPacking(unittest.TestCase):
    def test_every_inherited_timer_row_round_trips(self):
        p=Path(__file__).resolve().parents[2]/'MortalKombat/build/actors/timer_font.h'
        values=[int(n) for n in re.findall(r'\d+',p.read_text().split('=',1)[1])]
        data=pack(values);self.assertEqual(len(data),50)
        padded=data+b'\0'
        for index,expected in enumerate(values):
            bit=index*5;offset=bit//8
            actual=(padded[offset]+padded[offset+1]*256)>>(bit&7)&31
            self.assertEqual(actual,expected,(index//8,index%8))
    def test_all_bit_alignments_with_nonzero_last_row(self):
        rows=[n%32 for n in range(80)];data=pack(rows)+b'\xff'
        self.assertEqual([(int.from_bytes(data[n*5//8:n*5//8+2],'little')>>(n*5&7))&31 for n in range(80)],rows)

if __name__=='__main__':unittest.main()
