"""Shared native sprite conversion versus the prior projectile convention."""
import ctypes,itertools,struct,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

class SpriteReader(unittest.TestCase):
    def test_projection_mirroring_and_scratch_boundaries(self):
        text=(ROOT/'actor_video/sequence.inc').read_text()
        typedef=next(line for line in (ROOT/'actor_video/mechanics.inc').read_text().splitlines() if '} SpriteDraw;' in line)
        start=text.index('static __attribute__((noinline,noclone)) void SpriteRead(')
        fragment=text[start:text.index('\n}\n',start)+3]
        main=(ROOT/'actor_video/main.c').read_text()
        project=next(line for line in main.splitlines() if 's16 ProjectY(s16 y)' in line)
        fragment=typedef+'\n'+project+'\n'+fragment
        with tempfile.TemporaryDirectory() as d:
            source=Path(d)/'sprite.c';library=Path(d)/'sprite.so'
            source.write_text('''#include <stdint.h>
#include <string.h>
#include <assert.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;typedef uint32_t u32;
typedef u32 SpiAddress;
typedef struct __attribute__((packed)){u32 offset;u8 width,height;} PsxShotDraw;
static u8 walk_cache[256],input[9];
static void Read(SpiAddress a,void *dst,u16 n){assert(n==9);memcpy(dst,input,n);}
'''+fragment+'''
void exercise(const u8 *data,s16 x,s16 y,u8 face,u8 *out){
 memcpy(input,data,9);memset(walk_cache,165,sizeof walk_cache);
 SpriteRead(0,x,y,face);
 for(unsigned n=10;n<sizeof walk_cache;n++)assert(walk_cache[n]==165);
 memcpy(out,walk_cache,10);
}
''')
            subprocess.run(['cc','-std=c99','-O2','-shared','-fPIC','-fsanitize=undefined',
                '-fno-sanitize-recover=all',str(source),'-o',str(library)],check=True,capture_output=True)
            lib=ctypes.CDLL(str(library));lib.exercise.argtypes=[ctypes.c_void_p,ctypes.c_int16,ctypes.c_int16,ctypes.c_uint8,ctypes.c_void_p]
            output=ctypes.create_string_buffer(10);cases=0
            for width,height,dx,dy,x,y,face in itertools.product((0,2,62,112,254),(0,1,72,111),(-320,-61,0,127,320),(-128,-36,0,36,127),(-321,-3,0,1,2,3,320),(-600,-203,0,71,600),(0,1)):
                data=ctypes.create_string_buffer(struct.pack('<IBBhb',0x2c1234,width,height,dx,dy))
                lib.exercise(data,x,y,face,output)
                origin=-dx-width*2 if face else dx
                expected=(0x2c1234,width,height,((x+origin)//2)&~1,114+int(y*2/3)+dy)
                self.assertEqual(struct.unpack('<IBBhh',output.raw),expected)
                cases+=1
            self.assertEqual(cases,35000)

if __name__=='__main__':unittest.main()
