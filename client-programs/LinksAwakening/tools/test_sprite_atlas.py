"""Flat fallback sharing must preserve pixels and absolute SPI addresses."""
import unittest
from pack_sprites import assemble


class AtlasSharing(unittest.TestCase):
    def record(self,art,partitioned=True):
        return bytes(4)+bytes([1 if partitioned else 0])+bytes(15)+art+bytes(2)

    def verify(self,records,frames,expected_saved,extra):
        base=0x7000
        blob,saved=assemble(records,frames,base)
        self.assertEqual(saved,expected_saved)
        self.assertEqual(len(blob),len(records)*150+extra)
        for record,frame in zip(records,frames):
            pointer=int.from_bytes(record[148:150],'little')-base
            self.assertEqual(blob[pointer:pointer+128],frame)

    def test_duplicate_fallback_has_one_copy(self):
        frame=bytes(range(128))
        self.verify([self.record(bytes([255])*128)]*2,[frame]*2,128,128)

    def test_forward_inline_reference_needs_no_extra_copy(self):
        frame=bytes(range(128))
        self.verify([self.record(bytes([255])*128),self.record(frame,False)],
                    [frame,frame],128,0)

    def test_partitioned_inline_can_also_supply_flat_pixels(self):
        a=bytes([17])*128;b=bytes([34])*128
        self.verify([self.record(a),self.record(b)],[b,a],256,0)

    def test_distinct_fallbacks_remain_distinct(self):
        self.verify([self.record(bytes(128))]*2,
                    [bytes([17])*128,bytes([34])*128],0,256)


if __name__=='__main__':unittest.main()
