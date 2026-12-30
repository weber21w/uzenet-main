#!/usr/bin/env python3
from pathlib import Path
# Compact public-domain-style 5x7 bitmap alphabet (rows, low 5 bits).
G={
'0':[14,17,19,21,25,17,14],'1':[4,12,4,4,4,4,14],'2':[14,17,1,2,4,8,31],'3':[30,1,1,14,1,1,30],
'4':[2,6,10,18,31,2,2],'5':[31,16,16,30,1,1,30],'6':[14,16,16,30,17,17,14],'7':[31,1,2,4,8,8,8],
'8':[14,17,17,14,17,17,14],'9':[14,17,17,15,1,1,14],
'A':[14,17,17,31,17,17,17],'B':[30,17,17,30,17,17,30],'C':[14,17,16,16,16,17,14],
'D':[30,17,17,17,17,17,30],'E':[31,16,16,30,16,16,31],'F':[31,16,16,30,16,16,16],
'G':[14,17,16,23,17,17,15],'H':[17,17,17,31,17,17,17],'I':[14,4,4,4,4,4,14],
'J':[7,2,2,2,2,18,12],'K':[17,18,20,24,20,18,17],'L':[16,16,16,16,16,16,31],
'M':[17,27,21,21,17,17,17],'N':[17,25,21,19,17,17,17],'O':[14,17,17,17,17,17,14],
'P':[30,17,17,30,16,16,16],'Q':[14,17,17,17,21,18,13],'R':[30,17,17,30,20,18,17],
'S':[15,16,16,14,1,1,30],'T':[31,4,4,4,4,4,4],'U':[17,17,17,17,17,17,14],
'V':[17,17,17,17,17,10,4],'W':[17,17,17,21,21,21,10],'X':[17,17,10,4,10,17,17],
'Y':[17,17,10,4,4,4,4],'Z':[31,1,2,4,8,16,31],
':':[0,4,4,0,4,4,0],'-':[0,0,0,31,0,0,0],'/':[1,2,2,4,8,8,16],'.':[0,0,0,0,0,12,12],
' ':[0,0,0,0,0,0,0],
'>':[16,8,4,2,4,8,16],'<':[1,2,4,8,4,2,1],'+':[0,4,4,31,4,4,0],
'?':[14,17,1,2,4,0,4],"'":[0,4,4,0,0,0,0],'_':[0,0,0,0,0,0,31],'=':[0,31,0,31,0,0,0],
}
# RGB332 direct output: white glyph with black transparent-looking background.
BG=0x00; FG=0xff
CHARS=" 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ:-/.><+?'_="
root=Path(__file__).resolve().parents[1]
h=root/'hud_tiles.h'; c=root/'hud_tiles.c'
h.write_text("#ifndef UZESWOS_HUD_TILES_H\n#define UZESWOS_HUD_TILES_H\n#ifdef UZESWOS_HOST\n#include <stdint.h>\ntypedef uint8_t u8;\n#define PROGMEM\n#else\n#include <uzebox.h>\n#include <avr/pgmspace.h>\n#endif\n#define HUD_TILE_COUNT %du\nextern const u8 hudTiles[HUD_TILE_COUNT*64u] PROGMEM;\n#endif\n" % len(CHARS))
with c.open('w') as f:
    f.write('#include \"hud_tiles.h\"\nconst u8 hudTiles[HUD_TILE_COUNT*64u] PROGMEM={\n')
    for tile,ch in enumerate(CHARS):
        rows=G.get(ch,G['?'])
        data=[]
        for y in range(8):
            bits=rows[y] if y<7 else 0
            for x in range(8):
                on=(x>=1 and x<6 and (bits & (1<<(5-x)))) if y<7 else False
                data.append(FG if on else BG)
        f.write('/* %2d %r */\n    ' % (tile,ch))
        f.write(','.join('0x%02x' % v for v in data)+',\n')
    f.write('};\n')
print('generated',c,'tiles',len(CHARS),'bytes',len(CHARS)*64)
