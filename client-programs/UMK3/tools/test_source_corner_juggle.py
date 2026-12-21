"""Native reaction callback constants and unquantized trajectory fixtures."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_reactions import recipes,verify,KEEP_POSE
from source_actions import recipes as actions
from source_throws import recipes as throws
from source_legacy import array_payload

class CornerJuggle(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        root=Path(__file__).resolve().parents[1]
        d=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')))
        exe=d.get('MK3.EXE');verify(exe)
        cls.f=Fighter(d.get('KANO/KANO.BIN'),exe)
        cls.r=recipes(cls.f);cls.a=actions(cls.f,1);cls.t=throws(cls.f,cls.f,0)
        d.file.close()
    def test_inherited_long_addresses_keep_all_four_little_endian_bytes(self):
        import struct
        _,data=array_payload('static const u32 offsets[3] PROGMEM={1611412UL,1612948UL};','offsets')
        self.assertEqual(data,struct.pack('<3I',1611412,1612948,0))
    def test_grounded_corner_escape_exact_halving_and_mandatory_wait(self):
        r=self.r[98]
        self.assertEqual([m[0] for m in r['motion']],[0x59999]*11+[183500,91750,45875,22937,11468,5734,2867])
        self.assertTrue(all(p==KEEP_POSE for p,_,_ in r['stream']))
        self.assertEqual(r['length'],18)
    def test_punch_escape_stumble_is_three_native_pixels_scaled_once(self):
        self.assertTrue(all(m==(0x26666,0) for m in self.r[100]['motion']))
        self.assertEqual(self.r[100]['animation'],32)
    def test_air_duck_reactions_keep_distinct_corner_callback_ids(self):
        for k in (51,52):
            self.assertEqual(self.r[k*2]['flight'],(0x2cccc,-0x51999,0x6ccc))
    def test_air_punch_preserves_native_subpixels_before_scaling(self):
        r=self.r[20]
        self.assertEqual(r['motion'][:2],[(0x26666,-0x4ba66),(0x26666,-0x91599)])
        origin=-65536+60001
        self.assertEqual((origin+r['motion'][0][1])//65536,-5)
        self.assertEqual((origin+r['motion'][0][1])&65535,12283)
    def test_special_contact_flight_keeps_fractional_y(self):
        p=self.a['programs'][self.a['hit']]
        self.assertEqual(p['fractions'][:3],[0,33997,23347])
        self.assertEqual(len(p['fractions']),len(p['stream']))
    def test_all_controlled_motion_records_retain_both_axes(self):
        for p in self.a['programs']:
            self.assertEqual(len(p['velocities']),len(p['stream']))
            self.assertEqual(len(p['fractions']),len(p['stream']))
        p=self.a['programs'][self.a['hit']]
        self.assertEqual(p['velocities'][:3],[-0x40000]*3)
    def test_inherited_fixed_array_zero_padding_keeps_character_stride(self):
        _,data=array_payload('static const unsigned char a[3][4] PROGMEM={{1},{2,3},{4}};','a')
        self.assertEqual(data,bytes([1,0,0,0,2,3,0,0,4,0,0,0]))
        root=Path(__file__).resolve().parents[1]
        _,idle=array_payload((root.parent/'MortalKombat/build/actors/assets.h').read_text(),'mk_sequences')
        self.assertEqual(len(idle),420)
        self.assertEqual(idle[20:60],bytes(40))
    def test_throw_flight_retains_raw_velocity_and_fraction(self):
        p=self.t;i=p['release']
        self.assertEqual(p['motion'][i+1][0]-p['motion'][i][0],-0x80000)
        self.assertTrue(any(y for _,y in p['motion'][i:p['land']]))

if __name__=='__main__':unittest.main()
