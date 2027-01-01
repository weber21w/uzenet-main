import unittest
import bisect
from pathlib import Path
from psx_assets import Disc,Fighter
from source_bomb import verify,path,export,HOLD,DUD_HOLD,DISC_HOLD


class NativeBomb(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
        try:
            exe=d.get('MK3.EXE');cls.evidence=verify(exe)
            cls.rows=path(Fighter(d.get('ROBO2/ROBO2.BIN'),exe).ground)
        finally:d.file.close()

    def test_umk3_success_and_denied_holds_are_distinguished_from_mk3(self):
        self.assertEqual((HOLD,DUD_HOLD,DISC_HOLD),(22,18,18))
        self.assertEqual(self.evidence['0x8006a080'],'0x2c420002')

    def test_three_landings_precede_exactly_64_stationary_sleeps(self):
        land=[i for i,(_,flags) in enumerate(self.rows) if flags&16]
        self.assertEqual(land,[18,39,51])
        self.assertEqual([self.rows[i][1]>>4 for i in land],[3,1,3])
        self.assertEqual(len(self.rows)-land[-1],64)
        self.assertTrue(all((flags&3)==3 and dy==0 for dy,flags in self.rows[land[-1]:]))

    def test_compact_horizontal_speed_keeps_every_fractional_bit(self):
        for distance in range(244):
            for mid in (False,True):
                full=(distance<<16)>>(6 if mid else 5)
                for bounce in range(3):
                    self.assertEqual(((full>>8)>>bounce)*256,full>>bounce)

    def test_two_level_fraction_lookup_matches_all_word_values(self):
        from types import SimpleNamespace
        data=bytearray()
        def allocate(blob):
            start=len(data);data.extend(blob);return start
        meta=export(None,SimpleNamespace(ground=121),allocate)
        self.assertEqual((meta['path_count'],meta['class_page_count'],meta['fields']),(52,56,116))
        self.assertEqual(meta['class_bytes'],14592)
        for fraction in range(65536):
            page=data[meta['class_lookup']+(fraction>>8)]
            actual=data[meta['class_pages']+page*256+(fraction&255)]
            self.assertEqual(actual,bisect.bisect_right(meta['fraction_thresholds'],fraction)-1)
        self.assertTrue(all(rows[0]==(0,0) for rows in meta['paths']))
        self.assertLess(meta['path_bytes']+len(meta['fraction_thresholds'])*2+256,65536)


if __name__=='__main__':unittest.main()
