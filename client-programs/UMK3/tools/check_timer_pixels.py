"""All100 displayed timer values match the unchanged inherited 5x8 font."""
import json,struct
import numpy as np
from native_fixture import Scene
from native_picture import asset_dir


def exercise(api,symbols,reset):
    s=Scene(api,symbols);out=asset_dir();m=json.loads((out/'timer-bits.json').read_text());cases=[]
    reset(4);s.store('mk_bomb',bytes(22));s.store('mk_no_repell',[255])
    for number in range(100):
        def inject():
            # Prepare captured the HUD scalars immediately before the world
            # marker. Override that snapshot as well as the next logic value.
            s.store('mk_timer',[number]);s.store('draw_timer',[number]);s.store('mk_timeout',[0]);s.store('clock_fraction',[0])
        s.capture(inject)
        front=s.raw('walk_front',1)[0];data=api.memory('SPIRAM',front*65536+2*80,8*80)
        pixels=np.frombuffer(data,np.uint8).reshape(8,80)
        pixels=np.stack((pixels>>4,pixels&15),axis=-1).reshape(8,160)
        expected=np.full((8,12),15,np.uint8)
        for digit,value in enumerate((number//10,number%10)):
            for y,bits in enumerate(m['glyphs'][value]):
                for x in range(5):
                    if bits&(16>>x):expected[y,1+digit*6+x]=1
        assert np.array_equal(pixels[:,74:86],expected),('timer glyph pixels',number)
        cases.append(dict(timer=number))
    return dict(passed=True,cases=cases)
