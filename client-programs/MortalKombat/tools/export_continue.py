"""Resident native-font masks for continue/game-over over the defeat frame."""
from pathlib import Path
import numpy as np
from mk_font import text_image
O=Path(__file__).resolve().parents[1]/'build/actors'
chars='0123456789'+''.join(sorted(set('CONTINUEPRESS STARTGAME OVER')-{' '}))
rows=[]
for ch in chars:
 a=np.asarray(text_image(ch))[2:14];rows.extend(np.packbits((a[:,:,0]>0)&(a[:,:,3]>0),axis=1).flatten().tolist())
labels=['CONTINUE','PRESS START','GAME OVER']
h='static const u8 mk_continue_glyphs[] PROGMEM={'+','.join(map(str,rows))+'};\n'
for i,s in enumerate(labels):h+='static const u8 mk_continue_label%d[] PROGMEM={'%i+','.join(str(chars.index(c)) if c!=' ' else '255' for c in s)+',254};\n'
(O/'continue_font.h').write_text(h)
