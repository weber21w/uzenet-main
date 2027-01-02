"""The bounded height conversion must equal the prior wide expression."""
import subprocess,tempfile,unittest
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
class DrawHeight(unittest.TestCase):
    def test_all_signed_input_values_with_undefined_behavior_sanitizer(self):
        text=(ROOT/'actor_video/psx_reactions.inc').read_text()
        body=text.split('u8 PsxDrawHeight(s16 y){',1)[1].split('\n}',1)[0]
        project=next(line for line in (ROOT/'actor_video/main.c').read_text().splitlines() if 's16 ProjectY(s16 y)' in line)
        with tempfile.TemporaryDirectory() as d:
            source=Path(d)/'height.c';binary=Path(d)/'height'
            source.write_text('#include <stdint.h>\ntypedef uint8_t u8;typedef int16_t s16;typedef uint16_t u16;\n'
                +project+'\n'+'static u8 height(s16 y){'+body+'\n}\n'
                +'int main(void){for(int32_t n=-32768;n<=32767;n++){int16_t y=n;'
                +'uint16_t wide=y<0?-(int32_t)y*2/3:0;uint8_t expected=wide>255?255:wide;'
                +'if(height(y)!=expected)return 1;}return 0;}\n')
            subprocess.run(['cc','-std=c99','-O2','-fsanitize=undefined','-fno-sanitize-recover=all',
                str(source),'-o',str(binary)],check=True,capture_output=True)
            subprocess.run([str(binary)],check=True,capture_output=True)

if __name__=='__main__':unittest.main()
