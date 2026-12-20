from pathlib import Path
import os,subprocess,unittest
ROOT=Path(__file__).resolve().parents[1]
class EngineTests(unittest.TestCase):
    def test_naval_rules(self):
        exe=ROOT/'build/naval-check.exe';subprocess.run([os.environ.get('CC','C:/mingw32/bin/gcc.exe'),'-O2','-std=c99','-Wno-unused-function',str(ROOT/'tests/naval_check.c'),'-o',str(exe)],check=True)
        r=subprocess.run([str(exe)],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stdout+r.stderr);print(r.stdout.strip())
    def test_authoritative_core(self):
        exe=ROOT/'build/online-engine-check.exe';subprocess.run([os.environ.get('CC','C:/mingw32/bin/gcc.exe'),'-O2','-std=c99','-Wno-unused-function',str(ROOT/'tests/online_engine_check.c'),'-o',str(exe)],check=True)
        r=subprocess.run([str(exe)],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stdout+r.stderr);self.assertIn('PASS',r.stdout);print(r.stdout.strip())
    def test_roster_counters_and_economy(self):
        exe=ROOT/'build/roster-check.exe';subprocess.run([os.environ.get('CC','C:/mingw32/bin/gcc.exe'),'-O2','-std=c99','-Wno-unused-function',str(ROOT/'tests/roster_check.c'),'-o',str(exe)],check=True)
        r=subprocess.run([str(exe)],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stdout+r.stderr);self.assertIn('PASS',r.stdout);print(r.stdout.strip())
if __name__=='__main__':unittest.main()
