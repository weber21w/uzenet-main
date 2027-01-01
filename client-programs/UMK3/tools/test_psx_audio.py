"""Disc sample boundaries and the practical one-shot sound conversion."""
import unittest
from pathlib import Path
import numpy as np
from psx_assets import Disc
from psx_audio import SoundBank
from source_audio import cd_segments

ROOT=Path(__file__).resolve().parents[1]

class PsxAudio(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.disc=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')))
        cls.bank=SoundBank(cls.disc)
    @classmethod
    def tearDownClass(cls):cls.disc.file.close()
    def test_bank_and_fighter_lcd_agree(self):
        self.assertEqual(len(self.bank.samples),320)
        ids=self.bank.validate_lcd(self.disc.get('KANO/KANO.LCD'))
        self.assertEqual(len(ids),18)
        self.assertIn(215,ids)
    def test_wrong_lcd_sample_is_rejected(self):
        lcd=bytearray(self.disc.get('KANO/KANO.LCD'));lcd[2200]^=1
        with self.assertRaises(AssertionError):self.bank.validate_lcd(lcd)
    def test_kano_knife_decodes_from_its_native_sample(self):
        pcm,info=self.bank.pcm(168)
        self.assertEqual((info['patch'],info['sample'],info['dat_offset']),(206,215,1961984))
        self.assertGreater(len(pcm),1000)
        self.assertGreater(np.max(np.abs(pcm)),1000)
    def test_kano_swipe_uses_the_distinct_ochar_zero_sound(self):
        import re
        source=(ROOT/'build/reference/umk3/src/MKSOUND.C').read_text()
        self.assertRegex(source,r'short st_kano\[\]\s*=\s*\{\s*ST_KANO_AX,')
        labels=(ROOT/'build/reference/umk3/src/MK3SND.H').read_text()
        self.assertEqual(int(re.search(r'#define\s+ST_KANO_AX\s+(\d+)',labels)[1]),167)
        pcm,info=self.bank.pcm(167)
        self.assertEqual((info['patch'],info['sample'],info['dat_offset']),(109,150,1241088))
        self.assertEqual(info['sample_sha256'],'e57f6c80aa640b555e6d468ce7b55a299e95356e7b81b682daad6a44d6fd81d2')
        self.assertGreater(np.max(np.abs(pcm)),1000)
    def test_native_plain_winner_bank_and_character_offsets(self):
        segments=cd_segments(self.disc.get('MK3.EXE'))
        self.assertEqual({i:segments[i] for i in (19,20,21,23)},
            {19:(31,2252,7),20:(31,11252,7),21:(31,9752,7),23:(31,3752,7)})
        for i in (19,20,21,23):
            _,sector,seconds=segments[i]
            self.assertLess(sector%750+seconds*75,750,'winner excerpt crosses the next announcement')
    def test_sonya_bicycle_has_distinct_effect_and_voice_samples(self):
        import struct
        self.assertEqual(struct.unpack_from('<6H',self.disc.get('MK3.EXE'),
            0x80097644-0x80010000+2048),(176,177,178,179,180,181))
        for event,sample in ((179,229),(181,35)):
            pcm,info=self.bank.pcm(event)
            self.assertEqual(info['sample'],sample)
            self.assertIn(sample,self.bank.validate_lcd(self.disc.get('SONYA/SONYA.LCD')))
            self.assertGreater(np.max(np.abs(pcm)),1000)
    def test_liu_bicycle_matches_actual_ochar_table_and_lcd_sample(self):
        import struct
        e=self.disc.get('MK3.EXE');base=struct.unpack_from('<I',e,24)[0]
        table=struct.unpack_from('<I',e,0x80097798+13*4-base+2048)[0]
        self.assertEqual(struct.unpack_from('<H',e,table+4*2-base+2048)[0],318)
        pcm,info=self.bank.pcm(318)
        self.assertEqual((info['sample'],info['dat_offset']),(134,1105920))
        self.assertIn(134,self.bank.validate_lcd(self.disc.get('LKANG/LIUKANG.LCD')))
        self.assertGreater(np.max(np.abs(pcm)),1000)
    def test_fight_themes_skip_round_announcer_intro(self):
        segments=cd_segments(self.disc.get('MK3.EXE'))
        self.assertEqual([segments[i] for i in range(3)],[(17,1100,32),(19,1100,32),(20,1100,32)])
    def test_run_voice_and_footstep_tables_match_retail(self):
        import struct
        e=self.disc.get('MK3.EXE')
        for values in ((1,18,19,20,21,22,23,24),(132,133,134,135),
                       (3,0,3,2,4,1,0,5,5,4,1,7,3,6,5)):
            pattern=struct.pack('<'+'H'*len(values),*values)
            self.assertEqual(e.count(pattern),1,'native run sound/group table is absent or ambiguous')
    def test_exported_run_samples_use_native_wess_events(self):
        import json
        from native_picture import asset_dir
        from source_run import RUN_VOICE_BASE,FOOTSTEP_BASE
        clips=json.loads((asset_dir()/'audio.json').read_text())['clips']
        from source_run import audio
        self.assertNotIn(2,audio()['groups'])
        for i,event in [(RUN_VOICE_BASE+n,18+n) for n in range(7)]+[(FOOTSTEP_BASE+n,132+n) for n in range(4)]:
            if i==RUN_VOICE_BASE+2:
                self.assertEqual(clips[i]['kind'],'omitted');self.assertEqual(clips[i]['bytes'],0)
                continue
            pcm,info=self.bank.pcm(event)
            self.assertEqual(clips[i]['sequence'],event)
            self.assertEqual(clips[i]['sample_sha256'],info['sample_sha256'])
            self.assertGreater(np.max(np.abs(pcm)),1000)
    def test_cyrax_teleport_uses_retail_robot_drop_instead_of_raiden(self):
        import json,struct
        from native_picture import asset_dir
        e=self.disc.get('MK3.EXE');base=struct.unpack_from('<I',e,24)[0]
        table=struct.unpack_from('<I',e,0x80097798+8*4-base+2048)[0]
        event=struct.unpack_from('<H',e,table+7*2-base+2048)[0]
        clips=json.loads((asset_dir()/'audio.json').read_text())['clips']
        self.assertEqual(clips[40]['event'],'ST_ROBO_DROP')
        self.assertEqual(clips[40]['sequence'],event)
        self.assertEqual(clips[40]['offset'],clips[42]['offset'])
        self.assertEqual(clips[40]['offset'],clips[72]['offset'])
    def test_exported_cd_bytes_match_native_seek(self):
        import hashlib,json
        from native_picture import asset_dir
        info=json.loads((asset_dir()/'audio.json').read_text())
        for clip in info['clips']:
            if 'cd_track' not in clip:continue
            with (ROOT/'assets/ps1-data'/clip['source']).open('rb') as f:
                f.seek(clip['cue_start_bytes']+clip['cd_sector_offset']*2352)
                raw=f.read(clip['source_segment_bytes'])
            self.assertEqual(hashlib.sha256(raw).hexdigest(),clip['source_segment_sha256'])

if __name__=='__main__':unittest.main()
