"""Signed retail stage modules and native scroller boundary examples."""
from pathlib import Path
import unittest
from psx_assets import Disc
from psx_backgrounds import Arena,STAGES
from source_world import stage_record,camera_step,distance_cap,SCROLL_SPEEDS

class WorldRules(unittest.TestCase):
    def test_all_eleven_native_world_limits(self):
        root=Path(__file__).resolve().parents[1]
        disc=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')));self.addCleanup(disc.file.close)
        exe=disc.get('MK3.EXE')
        expected=[(480,64,880),(320,0,694),(320,0,640),(320,32,630),(320,16,616),(320,8,632),(320,0,640),(0,-272,280),(320,32,600),(320,0,580),(320,0,640)]
        for i,row in enumerate(expected):
            r=stage_record(Arena(disc,exe,i));self.assertEqual((r['initial'],r['left'],r['right']),row)
            self.assertEqual(r['player_left'],row[1]+46);self.assertEqual(r['player_right'],row[2]+281)
    def test_close_camera_midzone_is_75_native_pixels(self):
        cam=320<<16
        for center in (404,554):
            self.assertEqual(camera_step(cam,[(center-40)<<16,(center+40)<<16],[0,0],0,640),cam)
        self.assertEqual(camera_step(cam,[515<<16,595<<16],[0,0],0,640),cam+0x28000)
        self.assertEqual(camera_step(cam,[363<<16,443<<16],[0,0],0,640),cam-0x28000)
    def test_far_left_grace_has_priority_and_keeps_camera_fraction(self):
        cam=(320<<16)+12345
        self.assertEqual(camera_step(cam,[351<<16,595<<16],[0x2cccc,0],0,640),cam-0x30000)
    def test_speed_selection_rounds_up_to_source_table(self):
        cam=320<<16;positions=[600<<16,650<<16]
        for v in SCROLL_SPEEDS:
            self.assertEqual(camera_step(cam,positions,[v,0],0,640),cam+v)
        self.assertEqual(camera_step(cam,positions,[0xb0000,0],0,640),cam+0xa0000)
    def test_original_camera_may_step_past_limit_once(self):
        cam=639<<16
        self.assertEqual(camera_step(cam,[900<<16,950<<16],[0x60000,0],0,640),645<<16)
        self.assertEqual(camera_step(645<<16,[900<<16,950<<16],[0x60000,0],0,640),645<<16)

    def test_distance_cap_preserves_fractions_and_stops_outward_velocities(self):
        p=(400<<16)+12345;q=(660<<16)+54321
        self.assertEqual(distance_cap([p,q],[-0x30000,0x30000]),
            ([(408<<16)+12345,(652<<16)+54321],[0,0]))
        self.assertEqual(distance_cap([q,p],[0x30000,-0x30000]),
            ([(652<<16)+54321,(408<<16)+12345],[0,0]))
    def test_three_pixel_distance_tolerance_does_not_permit_outward_motion(self):
        self.assertEqual(distance_cap([400<<16,646<<16],[-0x30000,0x30000]),
            ([400<<16,646<<16],[0,0]))
        self.assertEqual(distance_cap([400<<16,647<<16],[0x30000,-0x30000]),
            ([402<<16,645<<16],[0x30000,-0x30000]))

if __name__=='__main__':unittest.main()
