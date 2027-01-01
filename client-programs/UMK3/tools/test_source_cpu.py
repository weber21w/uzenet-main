import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from source_cpu import LEVELS,definitions,odds,policy
from native_picture import asset_dir

ROOT=Path(__file__).resolve().parents[1]


class NativeCpuDifficulty(unittest.TestCase):
    def test_source_tables_and_combo_branch_have_independent_provenance(self):
        data=policy()
        self.assertEqual(data['source_sha256'],{
            'MKDRONE.C':'266a8e9830ad20a507df0154e0c4c3bbc1ba94f0c2ed9f73e703208eacd6390f',
            'MKCOMBO.C':'cfba9e31f4a9dbc99ec3c3e0d43cbdba07c97a677fc8690e205b52331e4c9a85'})
        self.assertEqual((data['combo_sleep_fields'],data['combo_min_native_difficulty']),(4,2))
        self.assertEqual(data['native_probability_tables']['rpt_counter_airborns'],(100,100,100,250,333,550,600,700,750,750))

    def test_reaction_odds_retain_all_nine_published_bytes(self):
        self.assertEqual(odds(),bytes((77,141,179,141,179,205,26,85,179)))
        self.assertEqual(LEVELS,(2,4,7))

    def test_exported_definitions_match_the_source_branch_and_profiles(self):
        header=(asset_dir()/'runtime_assets.h').read_text()
        for line in definitions():self.assertIn(line+'\n',header)

    def test_compiled_profile_selector_clamps_every_byte_and_uses_native_combo_cutoff(self):
        with tempfile.TemporaryDirectory(prefix='umk3-cpu-level-') as tmp:
            out=Path(tmp);code=out/'selector.c';library=out/'selector.so'
            code.write_text('#include <stdint.h>\ntypedef uint8_t u8;\n'+'\n'.join(definitions())+'\n#include "cpu_difficulty.h"\nu8 level(u8 value){return CpuNativeDifficulty(value);}\nu8 combos(u8 value){return CpuNativeDifficulty(value)>=MK_CPU_COMBO_THRESHOLD;}\n')
            subprocess.run(['cc','-shared','-fPIC','-O2','-I'+str(ROOT/'actor_video'),str(code),'-o',str(library)],check=True,capture_output=True)
            dll=ctypes.CDLL(str(library))
            for name in ('level','combos'):
                fn=getattr(dll,name);fn.argtypes=[ctypes.c_uint8];fn.restype=ctypes.c_uint8
            for value in range(256):
                expected=LEVELS[min(value,2)]
                self.assertEqual(dll.level(value),expected,value)
                self.assertEqual(bool(dll.combos(value)),expected>=2,value)


if __name__=='__main__':unittest.main()
