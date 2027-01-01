"""Native jump voice table, silent robot group and supplied WESS samples."""
import json,struct,unittest
from pathlib import Path
from native_picture import asset_dir
from psx_assets import Disc
from psx_audio import SoundBank
from source_movement import jump_audio,JUMP_VOICE_BASE

ROOT=Path(__file__).resolve().parents[1]

class JumpAudio(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.disc=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')))
        cls.bank=SoundBank(cls.disc)
    @classmethod
    def tearDownClass(cls):cls.disc.file.close()
    def test_both_jump_entries_call_the_same_source_voice_group(self):
        rule=jump_audio()
        self.assertEqual(rule['groups'],[3,4,0,6,5,5,1,5])
        self.assertEqual(rule['voices'],['GS_JUMP_GIRL','GS_JUMP_VP','GS_JUMP_DF','GS_JUMP_EB','GS_JUMP_JH',None,'GS_JUMP_KANG'])
        self.assertEqual(rule['silent_group'],5)
    def test_source_jump_table_matches_the_supplied_executable(self):
        # The final two groups belong to excluded Sheeva/Shao Kahn.
        pattern=struct.pack('<10H',1,78,79,80,81,82,65535,83,84,85)
        self.assertEqual(self.disc.get('MK3.EXE').count(pattern),1)
    def test_exported_jump_samples_match_native_wess_events(self):
        clips=json.loads((asset_dir()/'audio.json').read_text())['clips']
        for group,event in enumerate((78,79,80,81,82,None,83)):
            clip=clips[JUMP_VOICE_BASE+group]
            if event is None or group not in jump_audio()['groups']:
                self.assertEqual(clip['kind'],'omitted')
                self.assertEqual(clip['bytes'],0)
            else:
                pcm,info=self.bank.pcm(event)
                self.assertEqual(clip['sequence'],event)
                self.assertEqual(clip['sample_sha256'],info['sample_sha256'])
                self.assertGreater(len(pcm),0)

if __name__=='__main__':unittest.main()
