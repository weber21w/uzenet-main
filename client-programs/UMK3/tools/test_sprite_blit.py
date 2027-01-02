"""Actual shared sprite row arguments versus the prior projectile formula."""
import ctypes,itertools,struct,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

class SpriteBlit(unittest.TestCase):
    def test_rows_flags_rope_skip_and_signed_positions(self):
        text=(ROOT/'actor_video/sequence.inc').read_text()
        start=text.index('static __attribute__((noinline)) void SpriteBlit(')
        function=text[start:text.index('\n}\n',start)+3]
        typedef=next(line for line in (ROOT/'actor_video/mechanics.inc').read_text().splitlines() if '} SpriteDraw;' in line)
        with tempfile.TemporaryDirectory() as tmp:
            source=Path(tmp)/'blit.c';library=Path(tmp)/'blit.so'
            source.write_text('''#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;typedef int16_t s16;typedef uint32_t u32;
typedef u32 SpiAddress;
typedef struct __attribute__((packed)){u32 offset;u8 width,height;} PsxShotDraw;
static u8 line;static int32_t event[7];
static void RowBlit(SpiAddress a,s16 x,u8 w,u8 flags){
 event[0]=1;event[1]=a;event[2]=x;event[3]=w;event[4]=flags;
}
'''+typedef+'\n'+function+'''
void exercise(s16 top,u8 row,u8 width,u8 height,u8 skip,u8 flags,s16 x,int32_t *out){
 SpriteDraw d={{0x2c1234,width,height},x,top};line=row;memset(event,0,sizeof event);
 SpriteBlit(&d,flags,skip);memcpy(out,event,sizeof event);
}
''')
            subprocess.run(['cc','-std=c99','-O2','-shared','-fPIC','-fsanitize=undefined','-fno-sanitize-recover=all',str(source),'-o',str(library)],check=True,capture_output=True)
            lib=ctypes.CDLL(str(library));lib.exercise.argtypes=[ctypes.c_int16,*([ctypes.c_uint8]*5),ctypes.c_int16,ctypes.c_void_p]
            event=(ctypes.c_int32*7)();cases=0
            for width,height,top,row,flags,x in itertools.product((0,2,62,112,254),(0,1,72,111,255),(-32768,-204,-1,0,14,15,54,125,128,32767),(0,1,15,55,125,126,127),range(4),(-321,-3,0,3,160,320)):
                for skip in dict.fromkeys((0,width//2,width)):
                    lib.exercise(top,row,width,height,skip,flags,x,event)
                    dy=(row-top)&65535
                    expected=[0]*7 if dy>=height else [1,0x2c1234+dy*(width//2)+skip//2,x+(0 if flags&2 else skip),width-skip,flags,0,0]
                    self.assertEqual(list(event),expected)
                    cases+=1
            self.assertGreater(cases,100000)
if __name__=='__main__':unittest.main()
