"""Extract compact native MK digits for the round clock."""
from pathlib import Path
import numpy as np
from PIL import Image
from mk_font import text_image
out=Path(__file__).resolve().parents[1]/'build/actors'
rows=[]
for n in range(10):
 a=np.asarray(text_image(str(n),small=True,color=(255,255,255,255)).resize((5,8),Image.Resampling.NEAREST))
 rows.append([sum(1<<(4-x) for x in range(5) if a[y,x,0]>0 and a[y,x,3]>0) for y in range(8)])
(out/'timer_font.h').write_text('static const u8 mk_timer_digits[10][8] PROGMEM={'+','.join('{'+','.join(map(str,r))+'}' for r in rows)+'};\n')
