"""The fixed-roster selector must preserve every former behavior flag."""
import ctypes,re,shutil,subprocess,tempfile,unittest
from pathlib import Path
from native_picture import asset_dir

ROOT=Path(__file__).resolve().parents[1]


class FixedRosterBehaviors(unittest.TestCase):
    def test_all_sixteen_predicates_match_the_original_eight_flag_words(self):
        compiler=shutil.which('cc');self.assertIsNotNone(compiler)
        with tempfile.TemporaryDirectory(prefix='umk3-behaviors-') as d:
            out=Path(d);source=out/'probe.c';library=out/'probe.so'
            source.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;typedef uint32_t u32;typedef int32_t s32;
#define PROGMEM
#define pgm_read_byte(p) (*(const u8 *)(p))
#define MK_OIL_INK 3
#define MK_SMOKE_SFX 60
#define MK_RULE_FIGHTERS 0
u8 runtime_rules[280];
u8 mk_fighter[2];
#include "fighters.inc"
u8 behavior(u8 fighter,u16 flag){mk_fighter[0]=fighter;return !!FighterHas(0,flag);}
''')
            r=subprocess.run([compiler,'-shared','-fPIC','-O2','-I'+str(ROOT/'actor_video'),'-I'+str(asset_dir().resolve()),str(source),'-o',str(library)],capture_output=True,text=True)
            self.assertEqual(r.returncode,0,r.stderr)
            call=ctypes.CDLL(str(library)).behavior;call.argtypes=[ctypes.c_uint8,ctypes.c_uint16];call.restype=ctypes.c_uint8
            golden=(14,16,6145,1792,57344,224,0,66)
            for fighter,bits in enumerate(golden,1):
                for bit in range(16):self.assertEqual(call(fighter,1<<bit),bool(bits&(1<<bit)),(fighter,bit))

    def test_gameplay_requests_one_named_behavior_per_call(self):
        count=0
        for p in (ROOT/'actor_video').glob('*'):
            if p.suffix not in ('.c','.inc') or p.name=='fighters.inc':continue
            for flag in re.findall(r'FighterHas\([^,]+,([^\)]+)\)',p.read_text()):
                self.assertRegex(flag.strip(),r'^FT_[A-Z_]+$',p.name);count+=1
        self.assertGreater(count,25)


if __name__=='__main__':unittest.main()
