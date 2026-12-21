"""One-time extraction of the original repeated gnome/head football branches."""
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
p=R/'Barbarian.c';source=p.read_text()
anchor='\t\tif(g->GOTOU == 0 && g->football == 1){'
start=source.find(anchor)
if start>=0:
    end=source.index('\n\n\t\t/* afficheteombre label */',start)
    original=source[start:end]
else:
    original=(R/'tests/reference/head-football.inc').read_text().split('\n',1)[1].rstrip()
rows=[]
matches=list(re.finditer(r'if\(g->GOTOU == 0 && g->temps > g->reftempsB \+ (\d+)\)',original))
for i,m in enumerate(matches):
    body=original[m.end():matches[i+1].start() if i+1<len(matches) else len(original)]
    y=re.search(r'g->ySPRt = (\d+)',body);n=re.search(r'g->numerotete = (\d+)',body)
    rows.append((int(m[1]),int(y[1]) if y else 0,int(n[1]) if n else 0))
assert len(rows)==34 and rows[0]==(81,0,0) and rows[-1]==(1,0,0),rows
(R/'tests/reference/head-football.inc').write_text('/* Frozen pre-compaction source block. */\n'+original+'\n')
(R/'barbarian_head.inc').write_text('''/* Original ordered head-football deadlines, compacted without changing timing. */
static const u8 barbHeadFootball[][3] PROGMEM={
'''+''.join('    {%d,%d,%d},\n'%row for row in rows)+'''};
static void BarbarianHeadFootball(BarbarianState *g){
    if(g->GOTOU||g->football!=1)return;
    for(u8 i=0;i<sizeof barbHeadFootball/3;i++){
        if(g->temps<=g->reftempsB+pgm_read_byte(&barbHeadFootball[i][0]))continue;
        u8 y=pgm_read_byte(&barbHeadFootball[i][1]);
        if(y){g->ySPRt=y;g->xSPRt+=16;g->numerotete=pgm_read_byte(&barbHeadFootball[i][2]);}
        g->GOTOU=19;return;
    }
}
''')
if start>=0:
    source=source[:start]+'\t\tBarbarianHeadFootball(g);'+source[end:]
    source=source.replace('static BARB_NOINLINE void BarbarianPostDisplayLogic', '#include "barbarian_head.inc"\n\nstatic BARB_NOINLINE void BarbarianPostDisplayLogic',1)
    p.write_text(source)
