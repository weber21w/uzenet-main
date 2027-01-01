"""Line-rate assets and the relocated sector-rounded resident stage slot."""
import json,re,unittest,subprocess,sys,tempfile
from pathlib import Path
from export_psx_audio import RATE
from native_picture import asset_dir

ROOT=Path(__file__).resolve().parents[1]

class FullLineAudio(unittest.TestCase):
    def test_old_cached_banks_are_rejected_before_compilation(self):
        with tempfile.TemporaryDirectory(prefix='umk3-old-audio-') as tmp:
            path=Path(tmp);(path/'UMK3.ALL').write_bytes(b'old bank')
            (path/'audio.json').write_text(json.dumps(dict(sample_rate=15180,clips=[])))
            result=subprocess.run([sys.executable,str(ROOT/'tools/build.py'),'--reuse-assets','--build-dir',str(path),'--no-install'],capture_output=True,text=True)
            self.assertNotEqual(result.returncode,0)
            self.assertIn('Audio banks use an old sample rate',result.stderr)
            self.assertFalse((path/'MK.elf').exists())

    def test_encoder_matches_the_actual_kernel_line_clock(self):
        text=(ROOT.parents[1]/'kernel/defines.h').read_text()
        period=int(re.search(r'#define HDRIVE_CL\s+(\d+)',text)[1])+1
        self.assertEqual(RATE,round(28636360/period));self.assertEqual(period,1820)

    def test_every_nonempty_clip_was_converted_at_the_output_rate(self):
        meta=json.loads((asset_dir()/'audio.json').read_text())
        self.assertEqual(meta['sample_rate'],RATE)
        for c in meta['clips']:
            if c['bytes']:self.assertEqual(c['sample_rate'],RATE,c['name'])

    def test_audio_and_sector_rounded_stage_load_stay_below_framebuffers(self):
        out=asset_dir();world=json.loads((out/'world.json').read_text());audio=json.loads((out/'audio.json').read_text())
        size=max(c['bytes'] for c in world['stages']);slot=world['slot']
        self.assertEqual(slot%512,0);self.assertLessEqual(audio['end'],slot)
        self.assertEqual(slot+((size+511)//512)*512,61*65536)
        self.assertIn(f'#define MK_WORLD_SLOT {slot}UL',(out/'world_assets.h').read_text())

if __name__=='__main__':unittest.main()
