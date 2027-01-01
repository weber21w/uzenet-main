"""Source landing calls resolved through the supplied native triple-sound table."""
import json,struct,unittest
from pathlib import Path
from native_picture import asset_dir
from psx_assets import Disc
from source_object_flags import function
from source_movement import landing_audio

class LandingAudio(unittest.TestCase):
    def test_native_landing_call_reuses_the_third_footstep(self):
        for name in ('jump_up_land_jsrp','angle_jump_land_jsrp'):
            self.assertIn('tsound(0x18);',function('MKSTAT.C',name))
        root=Path(__file__).resolve().parents[1]
        d=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')))
        try:e=d.get('MK3.EXE')
        finally:d.file.close()
        pattern=struct.pack('<8H',348,349,346,353,354,403,0x8194,0x8195)
        self.assertEqual(e.count(pattern),1)
        pos=e.index(pattern);self.assertEqual(pos-2048+0x80010000,0x800974e0)
        self.assertEqual(struct.unpack_from('<H',e,pos+24*2)[0],0x8086)
        self.assertEqual(landing_audio(e)['clip'],84)
        c=json.loads((asset_dir()/'audio.json').read_text())['clips'][84]
        self.assertEqual((c['event'],c['sequence']),('RSND_FS3',134))
        self.assertEqual(c['sample_sha256'],'80b2f14efa93b67031f49ac33d9339a1c384cfa2a0d77d6591434d5521bde1c6')
if __name__=='__main__':unittest.main()
