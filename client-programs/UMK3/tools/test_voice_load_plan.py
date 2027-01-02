"""Actual C load plans: retained regions, prefetch, failure and commit order.

Filesystem/SPI calls are stubbed here. Full emulator loading must separately
check the bytes, interrupts, raster, and SD retries in the packaged program.
"""
import ctypes
import itertools
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path
from native_picture import asset_dir

ROOT = Path(__file__).resolve().parents[1]


def function(text, name):
    start = text.index('static __attribute__((noinline)) void ' + name + '(') if name == 'LoadPlanGet' else text.index('static u8 Load(')
    brace = text.index('{', start)
    end, depth = brace + 1, 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]


class VoiceLoadPlan(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        out = asset_dir()
        source = (ROOT / 'actor_video/main.c').read_text()
        macros = {}
        for p in out.glob('*.h'):
            macros.update({n: int(v) for n, v in re.findall(r'^#define (MK_\w+) (\d+)(?:UL)?\s*$', p.read_text(), re.M)})
        cls.constants = macros
        prefix = '#include <stdint.h>\n#include <string.h>\ntypedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef u32 SpiAddress;typedef int32_t s32;\n'
        prefix += '#define PROGMEM\n#define memcpy_P memcpy\n#define pgm_read_dword(p) (*(const u32 *)(p))\n#define MK_SKIP_INTRO 0\n#define FR_OK 0\n'
        prefix += '\n'.join(f'#define {n} {v}UL' for n, v in macros.items()) + '\n'
        prefix += re.search(r'static const u32 mk_world_offsets\[[^\]]*\] PROGMEM=\{[^}]+\};', (out / 'world_assets.h').read_text())[0] + '\n'
        prefix += re.search(r'typedef struct \{[^}]+\} LoadPlan;', source)[0] + '\n'
        prefix += r'''
typedef struct {u32 fsize;} FATFS;
static u8 walk_cache[64],walk_palette[16],graphics_loaded,mk_audio_loaded,mk_loaded_music,mk_world_loaded,mk_stage,mk_world_tick;
static s32 mk_camera;static u32 boot_loaded;
static u32 copies[6][4];static u8 copy_count,fail_copy;
static u8 pf_mount(FATFS *fs){return 0;}
static u8 pf_open(const char *name){((FATFS *)walk_cache)->fsize=61952UL+MK_ASSET_BYTES+MK_FRONT_BYTES+MK_AUDIO_BYTES+MK_WORLD_BYTES+MK_FATALITY_BYTES+MK_BOSS_BYTES+MK_COMMERCIAL_BYTES;return strcmp(name,"UMK3.UZE")!=0;}
static u8 SpiRamInitGetSize(void){return 64;}
static u8 CopyDiskBank(u32 source,u32 address,u32 bytes,u16 step){u8 n=copy_count++;copies[n][0]=source;copies[n][1]=address;copies[n][2]=bytes;copies[n][3]=mk_audio_loaded;return n==fail_copy?5:0;}
static void Read(u32 source,void *p,u16 bytes){}
static u16 StageInitial(void){return 640;}
'''
        source = (ROOT / 'actor_video/main.c').read_text()
        table = re.search(r'static const LoadPlan load_regions\[\] PROGMEM=\{.*?\n\};', source, re.S)[0]
        previous = (ROOT / 'tools/reference/load-plan-before-voices.inc').read_text()
        code = prefix + table + function(source, 'LoadPlanGet') + function(previous, 'LoadPlanGet').replace('LoadPlanGet(', 'PreviousPlanGet(', 1) + function(source, 'Load')
        code += r'''
void configure(u8 g,u8 a,u8 stage,u8 music,u8 world,u32 boot){graphics_loaded=g;mk_audio_loaded=a;mk_stage=stage;mk_loaded_music=music;mk_world_loaded=world;boot_loaded=boot;copy_count=0;fail_copy=255;memset(copies,0,sizeof copies);}
void plan(u8 previous,u8 front,u8 bank,u32 *out){LoadPlan p;if(previous)PreviousPlanGet(front,bank,&p);else LoadPlanGet(front,bank,&p);memcpy(out,&p,sizeof p);}
u8 load(u8 front,u8 fail){fail_copy=fail;return Load(front);}
u32 result(u8 n,u8 field){return field==4?copy_count:field==5?mk_audio_loaded:copies[n][field];}
'''
        cls.tmp = tempfile.TemporaryDirectory(prefix='umk3-voice-load-plan-')
        path = Path(cls.tmp.name)
        (path / 'probe.c').write_text(code)
        cc = shutil.which('cc')
        assert cc
        r = subprocess.run([cc, '-shared', '-fPIC', '-O2', '-fno-strict-aliasing', str(path / 'probe.c'), '-o', str(path / 'probe.so')], capture_output=True, text=True)
        assert r.returncode == 0, r.stderr
        cls.lib = ctypes.CDLL(str(path / 'probe.so'))
        cls.lib.configure.argtypes = [ctypes.c_uint8] * 5 + [ctypes.c_uint32]
        cls.lib.plan.argtypes = [ctypes.c_uint8] * 3 + [ctypes.POINTER(ctypes.c_uint32)]
        cls.lib.load.argtypes = [ctypes.c_uint8] * 2
        cls.lib.result.argtypes = [ctypes.c_uint8] * 2
        cls.lib.result.restype = ctypes.c_uint32

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def plan(self, old, frontend, bank):
        out = (ctypes.c_uint32 * 3)()
        self.lib.plan(old, frontend, bank, out)
        return tuple(out)

    def test_original_four_regions_keep_cache_and_prefetch_semantics(self):
        front = self.constants['MK_FRONT_BYTES']
        resident = self.constants['MK_AUDIO_RESIDENT_BYTES']
        for graphics, audio, frontend, stage, music_cached, world_cached, boot in itertools.product(
                (0, 1), (0, 1), range(3), range(11), (False, True), (False, True),
                (0, front - 1, front, front + 1, front + resident)):
            self.lib.configure(graphics, audio, stage, stage % 3 if music_cached else 255, stage if world_cached else 255, boot)
            for old, new in enumerate((0, 3, 4, 5)):
                self.assertEqual(self.plan(1, frontend, old), self.plan(0, frontend, new),
                                 (graphics, audio, frontend, stage, music_cached, world_cached, boot, old))

    def test_cold_voice_regions_load_before_resident_flag_and_survive_warm_load(self):
        self.lib.configure(0, 0, 0, 255, 255, 0)
        self.assertEqual(self.lib.load(1, 255), 0)
        self.assertEqual(self.lib.result(0, 4), 4)
        self.assertEqual([self.lib.result(n, 3) for n in range(4)], [0] * 4)
        self.assertEqual(self.lib.result(0, 5), 1)
        for region in (0, 1):
            self.assertEqual(self.lib.result(region + 1, 1), self.constants[f'MK_VOICE_REGION{region}_ADDRESS'])
            self.assertEqual(self.lib.result(region + 1, 2), self.constants[f'MK_VOICE_REGION{region}_BYTES'])
        self.lib.configure(1, 1, 0, 0, 0, 0)
        self.assertEqual(self.lib.load(1, 255), 0)
        self.assertEqual(self.lib.result(0, 4), 1)

    def test_failed_cold_region_never_commits_resident_audio(self):
        for fail in range(4):
            self.lib.configure(0, 0, 0, 255, 255, 0)
            self.assertEqual(self.lib.load(1, fail), 5)
            self.assertEqual(self.lib.result(0, 5), 0)

    def test_cold_match_failure_also_waits_for_music_and_world_before_commit(self):
        for fail in range(6):
            self.lib.configure(0, 0, 0, 255, 255, 0)
            self.assertEqual(self.lib.load(0, fail), 5)
            self.assertEqual(self.lib.result(0, 5), 0)

    def test_prefetched_front_and_resident_audio_still_require_both_voice_tails(self):
        self.lib.configure(0, 0, 0, 255, 255, self.constants['MK_FRONT_BYTES'] + self.constants['MK_AUDIO_RESIDENT_BYTES'])
        self.assertEqual(self.lib.load(1, 255), 0)
        self.assertEqual(self.lib.result(0, 4), 2)
        self.assertEqual([self.lib.result(n, 3) for n in range(2)], [0, 0])
        self.assertEqual(self.lib.result(0, 5), 1)


if __name__ == '__main__':
    unittest.main()
