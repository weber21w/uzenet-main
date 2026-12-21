"""Hand-authored MKANI scripts for the combat timeline interpreter."""
import struct
import unittest
from psx_assets import Fighter
from source_combat import part_start, script


def fighter(words):
    f=object.__new__(Fighter)
    f.data=struct.pack('<'+'I'*len(words),*words)
    return f


class CombatScripts(unittest.TestCase):
    def test_part_search_does_not_execute_an_earlier_loop(self):
        f=fighter([4,100,1,4,0,104,0])
        self.assertEqual(part_start(f,0,1),20)
        self.assertEqual(script(f,0,1,3),[(104,3,0,0)])

    def test_no_sleep_frame_remains_available_for_the_strike(self):
        self.assertEqual(script(fighter([4,100,5,104,0]),0,0,2),
                         [(100,2,0,0),(104,0,0,0)])

    def test_root_adjustment_truncates_before_viewport_scaling(self):
        self.assertEqual(script(fighter([4,3,12,100,0]),0,0,1),[(100,1,72,0)])

    def test_signed_root_adjustment(self):
        self.assertEqual(script(fighter([4,3,65524,100,0]),0,0,1),[(100,1,-72,0)])

    def test_flip_is_retained_through_following_frames(self):
        self.assertEqual(script(fighter([4,100,2,104,108,0]),0,0,2),
                         [(100,2,0,0),(104,2,0,1),(108,2,0,1)])

    def test_unknown_callback_is_rejected(self):
        with self.assertRaises(ValueError):script(fighter([4,6,123,100,0]),0,0,1)


if __name__=='__main__':unittest.main()
