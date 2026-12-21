#!/usr/bin/env python3
"""Render full authored layouts from runtime tile bytes for visual review."""
from pathlib import Path
from PIL import Image, ImageDraw
from build_map0_style_previews import map_tokens, resolve_defines, runtime_banks, global_tile, rgb
R=Path(__file__).resolve().parents[1]
out=Image.new('RGB',(1440,408),(20,20,20)); labels=ImageDraw.Draw(out)
for panel,(index,title) in enumerate([(12,'ROAD CLOSED: middle ring exposed; four guaranteed-drop blocks'),(22,'CURVEBOMB: corner feeds and inward arrow chains'),(24,'PIPE PANIC: uncapped pipe junctions')]):
    defs=resolve_defines(index); banks=runtime_banks(index,defs); grid=map_tokens(index)
    canvas=Image.new('RGB',(240,176))
    road=None
    if index==12:
        text=(R/'data/graphics/map12/map.inc').read_text().split('RoadUnderlay[165]',1)[1].split('{',1)[1].split('};',1)[0]
        road=[t.strip() for t in text.replace('\n','').split(',') if t.strip()]
        ringdefs={'0':0,'RH':1,'RV':2,'RRB':3,'RLB':4,'RTR':5,'RTL':6}
    for y,row in enumerate(grid):
        for x,token in enumerate(row):
            if index==12 and token=='B' and (x,y) not in {(6,2),(10,4),(8,8),(4,6)}: token='F'
            base={'F':defs['FLOOR_START'],'P':defs['FLOOR_START'],'B':defs['BLOCK_START'],'W':defs['WALL_START']}.get(token)
            if base is None and index==22:
                base=defs[{'AU':'CURVE_ARROW_UP','AD':'CURVE_ARROW_DOWN','AL':'CURVE_ARROW_LEFT','AR':'CURVE_ARROW_RIGHT'}[token]]
            if index==12 and token in ('F','P'):
                lane=ringdefs[road[y*15+x]]
                if lane: base=defs['SPECIAL_START']+(lane-1)*4
            for q in range(4):
                if base is not None: tile=base+q
                else:
                    if token.startswith('PV'): key='PIPE_V'+token[-1]+'_BASE'
                    elif token.startswith('PH'): key='PIPE_H'+token[-1]+'_BASE'
                    elif token in ('PTU','PTD'): key='PIPE_H0_BASE' if q&1 else 'PIPE_H1_BASE'
                    else: key='PIPE_V1_BASE' if q<2 else 'PIPE_V0_BASE'
                    tile=defs[key]+q
                im=Image.new('RGB',(8,8)); im.putdata([rgb(v) for v in global_tile(banks,tile)])
                canvas.paste(im,(x*16+(q&1)*8,y*16+(q>>1)*8))
    out.paste(canvas.resize((480,352),Image.Resampling.NEAREST),(panel*480,28))
    labels.text((panel*480+4,8),title,fill='white')
out.save(R/'tools/stage_layout_review.png')
print(R/'tools/stage_layout_review.png')
