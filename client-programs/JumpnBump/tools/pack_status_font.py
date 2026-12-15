"""Update the native status font with lossless five-row, 15-bit glyphs."""
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
text=(root/'data/net_font.inc').read_text().split('net_font[42][5]',1)[1].split('{',1)[1].split('};',1)[0]
rows=[int(n) for n in re.findall(r'\b[0-7]\b',re.sub(r'/\*.*?\*/','',text,flags=re.S))]
assert len(rows)==210
packed=[]
for i in range(0,210,5):
    word=sum(value<<(j*3) for j,value in enumerate(rows[i:i+5]));packed.extend([word&255,word>>8])
assert [((packed[i//5*2]|packed[i//5*2+1]<<8)>>(i%5*3))&7 for i in range(210)]==rows
path=root/'assembly/game.s';s=path.read_text();start=s.index('net_font:\n')+len('net_font:\n');end=s.index('.size net_font,',start)
path.write_text(s[:start]+' /* Five original 3-bit rows per little-endian word. */\n .byte '+','.join(map(str,packed))+'\n'+s[end:])
print('PASS status font: all 210 rows identical, 210 -> 84 flash bytes')
