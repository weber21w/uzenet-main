"""Stryker's baton toss (MKPROP prop_do_swat_zoom, tools/source_zoom.py) on AVR.

Forward, Forward + X hops him through his opponent (sans_repell_3 every
field). The baton strikes behind him (STRKTBL 0x15); a hit freezes the
victim while he slides on until 39 pixels past or 77 from an edge, then the
victim rides the baton (ANIM 58 offsets) and flies back at him for 32
points. A block puts him six pixels behind his opponent's root and he flips
away. ZOOM_SHOTS=<folder> also saves a screenshot every other field;
ZOOM_SKIP_HITS=1 runs only the block, miss and wall cases.
"""
import json,os,struct
from pathlib import Path
from native_fixture import Scene
from source_damage_freeze import display_damage
from source_zoom import BLOCK_VY,BLOCK_G
OUT=Path(__file__).resolve().parents[1]/'build/actors'
STRYKER=7
HK,BLOCK=512,2048
OPPONENTS=(1,2,3,4,5,6,7,8)
ACT_RUSH,ACT_THROWN=12,17
ZOOM_SFX,ZOOM_THROW_SFX,WHOOSH_SFX=73,74,45


def exercise(api,symbols,reset):
    scene=Scene(api,symbols);cases=[];keys=[0,0]
    data=json.loads((OUT/'zoom.json').read_text());owner=data['owner']
    shots=os.environ.get('ZOOM_SHOTS')
    def val(n,p=0):return scene.raw(n,p+1)[p]
    def word(n,p=0):return struct.unpack('<2h',scene.raw(n,4))[p]
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(pad=None):
        run('mk_input_ready');scene.write('mk_input_raw',list(struct.pack('<2H',*(pad or keys))));run('mk_simulated')
    def root(p):return word('mk_x',p)*2+48+(val('position_fraction',p)>>3)
    def command(steps):
        for pad in steps:
            for _ in range(3):field([pad,keys[1]])
    def prepare(opponent,mirror,gap,guard=False,wall=False):
        reset(STRYKER,mirror);scene.write('mk_fighter',[STRYKER,opponent]);scene.write('mk_roster',[STRYKER,opponent])
        scene.write('mk_x',[80+gap//2,80-gap//2] if mirror else [80-gap//2,80+gap//2])
        if wall:
            left,right=scene.bounds();edge=(left if mirror else right)+(48<<16)
            inside=-1 if not mirror else 1
            scene.place_roots([edge+inside*(gap+20)*65536,edge+inside*20*65536]);scene.face_players()
        keys[:]=[0,BLOCK if guard else 0]
        for _ in range(4):field()
        return 64 if mirror else 128
    def toss(opponent,mirror,gap,guard=False,wall=False,label=''):
        f=prepare(opponent,mirror,gap,guard,wall);start=(root(0),root(1))
        command([f,0,f|HK])
        assert val('mk_action')==ACT_RUSH and val('mk_strike_kind')==14,(label,opponent,mirror,'baton toss did not start',val('mk_action'),val('mk_strike_kind'))
        assert val('audio_sfx_last')==ZOOM_SFX,(label,'no ST_SWAT_ZOOM',val('audio_sfx_last'))
        return start
    def shot(name):
        if shots:api.screenshot(Path(shots)/name)

    # Hit: he dives through, catches, slides past, swings and throws.
    for opponent in ([] if os.environ.get("ZOOM_SKIP_HITS") else OPPONENTS):
        for mirror in (False,True):
            start=toss(opponent,mirror,60,label='hit');side=-1 if mirror else 1
            n=0
            while not val('mk_throw_owner') and n<len(owner['miss']):field();n+=1
            assert val('mk_throw_owner')==1 and val('mk_action',1)==ACT_THROWN,(opponent,mirror,'baton missed a close opponent',n)
            caught=n;field();n+=1
            assert val('audio_sfx_last')==ZOOM_THROW_SFX,(opponent,mirror,'no ST_SWAT_ZOOM_THROW',val('audio_sfx_last'))
            held=scene.q16(1);target=data['targets'][[1,2,3,5,6,4,7,8].index(opponent)]
            stream=target['stream'];slide=0
            while val('mk_throw_tick')<=data['carry']:
                assert scene.q16(1)==held,(opponent,mirror,'victim moved while held',slide)
                gap=(root(0)-root(1))*side;field();slide+=1
                assert slide<=data['carry'],(opponent,mirror,'slide never ended')
            # The visit that ends the slide tests the last slide field's roots.
            assert gap>=data['past'],(opponent,mirror,'slide stopped short',gap)
            assert val('audio_sfx_last')==WHOOSH_SFX,(opponent,mirror,'no swing whoosh')
            # Both scripts: his offsets in Stryker's frame (thrown victims face
            # him). MKREPELL is live again three fields after the slide's last
            # sans_repell_3, so a close offset (under 48) parts them 3+3.
            rel=root(1)-root(0);pushes=0
            assert rel==stream[data['carry']][2]*side,(opponent,mirror,'first offset',rel)
            while val('mk_throw_tick')<target['release']: # Row 'release' starts the flight.
                before=root(0);field()
                row=stream[val('mk_throw_tick')-1]
                base=row[2]*side if row[5]&8 else rel
                rel=root(1)-root(0);moved=root(0)-before
                if rel!=base:
                    assert abs(base)<48 and rel==base+(6 if base>0 else -6) and moved==(-3 if base>0 else 3),(opponent,mirror,val('mk_throw_tick'),'victim offset',rel,base,moved)
                    pushes+=1
                else:assert moved==0,(opponent,mirror,val('mk_throw_tick'),'Stryker moved during the swing',moved)
            flight=[]
            for m in range(120):
                if not val('mk_action',0) and not val('mk_action',1) and not val('mk_throw_owner'):break
                flight.append(root(1));field()
            else:raise AssertionError((opponent,mirror,'toss never ended'))
            assert (root(1)-root(0))*side<0,(opponent,mirror,'victim did not land on his far side',root(0),root(1))
            assert (word('mk_damage',1),val('mk_psx_fraction',1))==display_damage(1+data['damage']),(opponent,mirror,'damage',word('mk_damage',1))
            assert struct.unpack('<2H',scene.raw('mk_hits',4))[0]==1,(opponent,mirror,'hits')
            cases.append(dict(test='hit',opponent=opponent,mirror=mirror,caught_on=caught,slide=slide,past=gap,repell_pushes=pushes,flight_fields=len(flight)))
        print('Baton toss hit passed against',opponent,flush=True)

    # Blocked: six pixels behind his opponent's root, then the flip away.
    for opponent in OPPONENTS:
        for mirror in (False,True):
            toss(opponent,mirror,60,guard=True,label='block');side=-1 if mirror else 1
            n=0
            while not struct.unpack('<2H',scene.raw('mk_blocks',4))[1] and n<len(owner['miss']):held=scene.q16(1);field();n+=1
            assert struct.unpack('<2H',scene.raw('mk_blocks',4))[1]==1 and not val('mk_throw_owner'),(opponent,mirror,'not blocked',n)
            # zoom_blocked: six pixels behind him, then the flip's first
            # flight step (under a pixel, away from him) in the same field.
            back=(scene.q16(1)-scene.q16(0))*side/65536
            assert scene.q16(1)==held and 6<=back<7,(opponent,mirror,'blocked placement',back)
            m=0;ys=[]
            while val('mk_action')==ACT_RUSH:
                ys.append(word('mk_prop_y'));field();m+=1
                assert m<=len(owner['blocked'])+2,(opponent,mirror,'blocked flip never landed')
            # The flip arcs up and lands as MK3's flight does: the field that
            # crosses the floor ends it (its program runs on only as a cap).
            y=0;vy=BLOCK_VY;cross=0
            while y<=0:vy+=BLOCK_G;y+=vy;cross+=1
            assert min(ys)<-60 and len(ys)==cross and ys[-1]>0>ys[-2],(opponent,mirror,'blocked flight',cross,ys)
            assert word('mk_damage',1)==0 or struct.unpack('<2H',scene.raw('mk_hits',4))[0]==0,(opponent,mirror,'blocked toss hurt')
            cases.append(dict(test='blocked',opponent=opponent,mirror=mirror,blocked_on=n,fields=m))
        print('Baton toss block passed against',opponent,flush=True)

    # Miss: a far opponent; he lands where the hop ends and stands.
    for mirror in (False,True):
        start=toss(1,mirror,240,label='miss')
        n=0
        while val('mk_action')==ACT_RUSH:
            field();n+=1;assert n<=len(owner['miss'])+2,(mirror,'miss never ended')
        assert not val('mk_throw_owner') and struct.unpack('<2H',scene.raw('mk_hits',4))[0]==0,(mirror,'far toss connected')
        travel=(root(0)-start[0])*(-1 if mirror else 1)
        assert travel>=100,(mirror,'hop too short',travel)
        cases.append(dict(test='miss',mirror=mirror,fields=n,travel=travel))

    # A wall ends the slide early (closest edge under 77).
    for mirror in (False,True):
        toss(1,mirror,40,wall=True,label='wall');side=-1 if mirror else 1
        n=0
        while not val('mk_throw_owner') and n<len(owner['miss']):field();n+=1
        assert val('mk_throw_owner')==1,(mirror,'no catch at the wall',n)
        slide=0
        while val('mk_throw_tick')<=data['carry']:gap=(root(0)-root(1))*side;field();slide+=1;assert slide<=data['carry']
        assert gap<data['past'],(mirror,'wall did not end the slide',gap)
        for m in range(200):
            if not val('mk_action',0) and not val('mk_action',1) and not val('mk_throw_owner'):break
            if m==20:shot(f'zoom-wall-{int(mirror)}.png')
            field()
        else:raise AssertionError((mirror,'wall toss never ended'))
        cases.append(dict(test='wall',mirror=mirror,slide=slide))
    print('Baton toss miss and wall passed',flush=True)
    return dict(passed=True,cases=cases)
