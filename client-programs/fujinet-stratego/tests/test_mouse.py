import subprocess,unittest
from pathlib import Path
class MouseTests(unittest.TestCase):
    def test_raw_snes_hyperkin_frames(self):
        root=Path(__file__).resolve().parents[1];exe=root/'default/mouse-check.exe'
        subprocess.run(['C:/mingw32/bin/gcc.exe','-O2',str(root/'tests/mouse_check.c'),'-o',str(exe)],check=True)
        result=subprocess.run([str(exe)],capture_output=True,text=True,check=True)
        self.assertIn('PASS',result.stdout)
