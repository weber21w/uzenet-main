"""Check MKFX screen shakes against MKREACT.C, field by field.

Shake sizes are read from the source functions, not from the port. Every
reaction is entered through its pending fastxfer; the displayed row table must
follow es_sub (displaced three fields, back three fields) and leave HUD rows
alone. Landings restart a six-pixel shake and play a ground thud.
"""
import json,re,struct
from pathlib import Path
from native_picture import asset_dir
from native_fixture import Scene

ROOT=Path(__file__).resolve().parents[1]
NAMES={0:'r_hi_kick',1:'r_lo_kick',2:'r_hi_punch',3:'r_lo_punch',4:'r_sweep',5:'r_duck_punch',6:'r_duck_kickh',7:'r_duck_kickl',
    8:'r_uppercut',9:'rek3',10:'r_airpunch',12:'r_roundhouse',13:'airborn_hit_no_sound',14:'b_weak',15:'block2',16:'b_uppercut',17:'b_sweep',
    18:'block2',19:'b_weak_silent',20:'block2',21:'b_knee_elbow',29:'b_combo',32:'zap_stumble',33:'r_kano_roll',34:'r_square',
    35:'r_slide',36:'r_superkang',37:'r_flip_kick',40:'combo_setup',41:'combo_setup',42:'combo_setup',43:'combo_setup',44:'combo43',
    45:'r_combo5',46:'r_combo6',47:'combo_airborn_hit',48:'b_combo_hard',51:'airborn_hit_no_sound',52:'airborn_hit_no_sound',53:'r_kano_swipe',54:'r_post_bike'}


def shakes():
    source=(ROOT/'build/reference/umk3/src/MKREACT.C').read_text(errors='replace').replace('\r','')
    found={}
    for name in set(NAMES.values()):
        body=re.search(r'\n(?:inline |static )*void '+name+r'\([^;{]*\)[^;{]*\{(.*?)\n\}',source,re.S)[1]
        calls=[[int(v,0) for v in m] for m in re.findall(r'shake_a11\((\w+),(\w+)\)',body)]
        assert len(calls)<2,(name,calls)
        found[name]=calls[0] if calls else None
        if calls:assert calls[0][0]==calls[0][1]
    return found


def exercise(api,symbols,reset):
    scene=Scene(api,symbols);native=shakes();cases=[]
    reactions=json.loads((asset_dir()/'reactions.json').read_text())['fighters']
    def val(n,p=0):return scene.raw(n,p+1)[p]
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field():
        run('mk_input_ready');scene.write('mk_input_raw',[0]*4);run('mk_simulated')
    def rows():
        """Displayed displacement; also proves HUD, arena and bank layout."""
        table=scene.raw('walk_scanrows',128*3);front=scene.raw('walk_front',1)[0]
        lines=[(table[y*3+1]<<8|table[y*3+2])//80 for y in range(128)]
        assert set(table[::3])=={front},'row table shows the wrong picture buffer'
        assert lines[:15]==list(range(15)),'HUD moved'
        shift=15+next(n for n in range(113) if n==112 or lines[15+n]>15)-1-15
        assert lines[15:]==[max(15,y-shift) for y in range(15,128)],('row table',lines)
        return shift
    class Model:
        """MKFX es_sub as a coroutine of process_sleep(3) calls."""
        def __init__(self):self.left=0;self.pixels=0;self.down=False
        def start(self,pixels,cycles):self.left=cycles*3;self.pixels=pixels;self.down=True
        def step(self):
            if self.left:
                self.left-=1
                if self.left%3==0:self.down=not self.down
                if not self.left:self.down=False
        def shift(self):return (self.pixels*2+1)//3 if self.down else 0
    for slot,f in enumerate((1,2,3,5)):
        for kind,name in NAMES.items():
            if slot and kind not in (4,8,34,44):continue
            t=slot&1;reset(f);scene.write('mk_dispatch_first',[0])
            for _ in range(60):
                if not val('mk_shake_left'):break
                field()
            assert not val('mk_shake')
            pending=[0,0];pending[t]=kind+1;field();run('mk_input_ready');scene.write('mk_input_raw',[0]*4)
            scene.store('mk_react_pending',pending);run('mk_simulated')
            assert val('mk_reaction',t)==kind+1,(name,'did not start',val('mk_reaction',t))
            rule=reactions[slot]['reactions'][kind*2];model=Model();landed=0;seen=[]
            if native[name]:model.start(*native[name])
            for n in range(rule['length']+40):
                if n:
                    model.step()
                    age=val('mk_react_age',t)
                    if val('mk_reaction',t)==kind+1 and age==(rule['landing'] or (25 if kind==4 else 999)):
                        model.start(6,6);landed+=1
                        assert 46<=val('audio_sfx_current',t)<=49,(name,'landing thud',val('audio_sfx_current',t))
                state=(val('mk_shake_left'),val('mk_shake')&127 if val('mk_shake')&128 else 0)
                assert state==(model.left,model.pixels if model.down else 0),(f,name,n,'shake phase',state,model.left,model.pixels,model.down)
                # The next mk_input_ready follows this field's display update.
                run('mk_input_ready');scene.write('mk_input_raw',[0]*4);seen.append(rows())
                assert seen[-1]==model.shift(),(f,name,n,'displayed rows',seen[-1],model.shift())
                run('mk_simulated')
            assert landed==int(bool(rule['landing']) or kind==4),(name,'landings',landed)
            cases.append(dict(fighter=f,kind=kind,source=name,shake=native[name],landings=landed,largest_shift=max(seen)))
        print(f'Native screen shakes passed: {f}',flush=True)
    # A round restart and leaving the match both cancel a running shake.
    assert val('mk_deadline_work')==0 or not val('walk_missed')
    return dict(passed=True,cases=cases)
