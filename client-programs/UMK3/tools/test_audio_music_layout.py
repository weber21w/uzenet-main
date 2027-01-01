"""The source selector preserves every ID, including unused/invalid ones.

Compile the exact function without closed-world LTO caller constraints. The
actual linked AVR model separately checks the five reachable music IDs.
"""
import ctypes,re,shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

class MusicLayout(unittest.TestCase):
    def test_all_byte_ids_and_retained_invalid_state(self):
        compiler=shutil.which('cc');self.assertIsNotNone(compiler)
        text=(ROOT/'actor_video/audio_stream.h').read_text()
        start=text.index('void AudioSelectTrack(');end=text.index('{',start)+1;depth=1
        while depth:
            depth+=(text[end]=='{')-(text[end]=='}');end+=1
        function=text[start:end]
        with tempfile.TemporaryDirectory(prefix='umk3-music-layout-') as directory:
            out=Path(directory);source=out/'selector.c';library=out/'selector.so'
            source.write_text('#include <stdint.h>\ntypedef uint8_t u8;\n#define MK_NATIVE_MUSIC_LAYOUT 1\n'
                'static u8 audio_commercial,music_first,music_end,music_loop;\n'+function+'\n'
                'void probe(u8 id,u8 first,u8 end,u8 loop,u8 *out){audio_commercial=1;music_first=first;music_end=end;music_loop=loop;'
                'AudioSelectTrack(id);out[0]=music_first;out[1]=music_end;out[2]=music_loop;out[3]=audio_commercial;}\n')
            result=subprocess.run([compiler,'-shared','-fPIC','-O2',str(source),'-o',str(library)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            probe=ctypes.CDLL(str(library)).probe;probe.argtypes=[ctypes.c_uint8]*4+[ctypes.POINTER(ctypes.c_uint8)]
            for initial in ((0,1,2),(23,42,17),(255,255,255)):
                for id in range(256):
                    actual=(ctypes.c_uint8*4)();probe(id,*initial,actual)
                    expected=(0,3,0) if id<3 else (3,6,3) if id==9 else (6,8,6) if id==10 else (255,255,255) if id<11 else (255,initial[1],initial[2])
                    self.assertEqual(tuple(actual),(*expected,0),(id,initial))

if __name__=='__main__':unittest.main()
