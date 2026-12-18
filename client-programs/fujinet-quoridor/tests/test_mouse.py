import subprocess,unittest
from pathlib import Path
class Mouse(unittest.TestCase):
    def test_raw_snes_hyperkin_frames(self):
        root=Path(__file__).resolve().parents[1]
        result=subprocess.run([str(root/'default/mouse-check.exe')],capture_output=True,text=True,check=True)
        self.assertIn('PASS',result.stdout)
