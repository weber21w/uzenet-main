#!/usr/bin/env python3
"""Execute the game's rock step against an independent one-pixel sweep."""
from pathlib import Path
import subprocess
import tempfile
import re

root=Path(__file__).resolve().parents[1]
source=(root/'digdug.c').read_text()
start=source.index('static bool AdvanceFallingRock(')
end=source.index('\nbool UpdateRocks(',start)
function=source[start:end]
reference=(root/'tools/reference/7800/ARRAYS.S').read_text()
match=re.search(r'RFALLTBL\s+DB\s+([\d,]+)',reference)
assert match and [int(n) for n in match[1].split(',')]==[1,2,2,2,1,2,2]
test=r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#define MAP_PIXEL_X_OFF 0
#define MAP_PIXEL_Y_OFF 16
#define MAP_HEIGHT 12
uint8_t r_x[2],r_y[2];
uint16_t support;
uint8_t expected_x;
bool CanSupportRock(uint8_t x,uint8_t row){
    assert(x==expected_x);
    return row>=12 || (support & (1u<<row));
}
'''+function+r'''
int main(void){
    for(uint16_t mask=0;mask<4096;mask++){
        support=mask;
        expected_x=mask%12;
        for(uint8_t rock=0;rock<2;rock++){
            r_x[rock]=expected_x*16;
            for(uint16_t y=16;y<=192;y++)for(uint8_t step=1;step<=2;step++){
                uint16_t want=y;
                bool stop=false;
                for(uint8_t n=0;n<step;n++){
                    want++;
                    if(want>=192){ want=192; stop=true; break; }
                    if(!((want-16)&15) && (support & (1u<<(((want-16)>>4)+1)))){
                        stop=true; break;
                    }
                }
                r_y[rock]=y;
                bool landed=AdvanceFallingRock(rock,step);
                assert(landed==stop && r_y[rock]==want);
            }
        }
    }
    /* Regression: cadence reaches offset 15, then jumps directly to 17. */
    support=1u<<2; expected_x=0; r_x[0]=0; r_y[0]=16;
    const uint8_t cadence[]={1,2,2,2,1,2,2};
    bool landed=false;
    for(uint8_t tick=0;tick<9;tick++){
        landed=AdvanceFallingRock(0,cadence[tick%7]);
        assert(!landed);
    }
    assert(r_y[0]==31);
    assert(AdvanceFallingRock(0,cadence[9%7]));
    assert(r_y[0]==32);
}
'''
with tempfile.TemporaryDirectory() as folder:
    c=Path(folder)/'rock.c'; exe=Path(folder)/'rock'
    c.write_text(test)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined',str(c),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('Rock landing: PASS (all 4096 support masks, both slots, all positions/steps, 15->17 regression)')
