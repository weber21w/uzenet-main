import unittest
import numpy as np
from psx_select import compose,ROSTER


class PrepackedSelection(unittest.TestCase):
    def test_both_prepacked_orientations_preserve_every_selection_screen(self):
        rng=np.random.default_rng(247)
        base=bytes(256)+rng.integers(0,256,10240,dtype=np.uint8).tobytes()
        original=rng.integers(0,256,len(ROSTER)*1260,dtype=np.uint8).tobytes()
        paired=bytearray()
        for n in range(len(ROSTER)):
            panel=original[n*1260:(n+1)*1260];paired.extend(panel)
            reverse=np.frombuffer(panel,np.uint8).reshape(63,20).copy()
            # Model the old AVR's nibble swap and reversed byte order.
            for y in range(54):
                for x in range(20):
                    value=panel[y*20+19-x]
                    reverse[y,x]=((value&15)<<4)|(value>>4)
            paired.extend(reverse.tobytes())
        for a in ROSTER:
            for b in ROSTER:
                for mode in (0,1):
                    for active in (0,1):
                        self.assertEqual(compose(base,original,(a[0],b[0]),mode,active),compose(base,paired,(a[0],b[0]),mode,active))


if __name__=='__main__':unittest.main()
