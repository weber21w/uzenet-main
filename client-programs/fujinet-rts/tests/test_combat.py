"""Run the same portable combat implementation used by the native Atari client."""
import os,subprocess,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class CombatTests(unittest.TestCase):
    def test_native_combat_rules(self):
        exe=ROOT/'build/combat-check.exe'
        subprocess.run([os.environ.get('CC','C:/mingw32/bin/gcc.exe'),'-std=c99','-O2','-Wall','-Wextra','-Wno-misleading-indentation',str(ROOT/'tests/combat_check.c'),'-o',str(exe)],check=True)
        r=subprocess.run([str(exe)],capture_output=True,text=True)
        self.assertEqual(r.returncode,0,r.stdout+r.stderr)
        self.assertIn('checks passed',r.stdout);print(r.stdout.strip())
if __name__=='__main__':unittest.main()
