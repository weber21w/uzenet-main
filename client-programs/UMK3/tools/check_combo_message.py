"""MKUTIL back_to_normal / MKFX fx_combo: trigger, numbers, path and pixels."""
import json
from pathlib import Path
import numpy as np
from PIL import Image
from native_fixture import Scene

OUT=Path(__file__).resolve().parents[1]/'build/actors'


def screen(scene):
    bank=scene.raw('walk_front',1)[0]
    packed=np.frombuffer(scene.api.memory('SPIRAM',bank*65536,10240),np.uint8).reshape(128,80)
    return np.stack((packed>>4,packed&15),axis=-1).reshape(128,160)


def save(scene,indices,path):
    palette=np.frombuffer(scene.raw('walk_palette',16),np.uint8).astype(int)
    colors=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1).astype(np.uint8)
    Image.fromarray(colors[indices]).resize((640,512),Image.Resampling.NEAREST).save(path)


def exercise(api,symbols,reset):
    scene=Scene(api,symbols);meta=json.loads((OUT/'specials.json').read_text())['combo_message'];cases=[]
    bank=(OUT/'MK.DAT').read_bytes()
    def unpack(address,width,height):
        p=np.frombuffer(bank[address:address+width*height//2],np.uint8).reshape(height,width//2)
        return np.stack((p>>4,p&15),axis=-1).reshape(height,width)
    words=unpack(meta['words'],64,24);digits=unpack(meta['digits'],8,120).reshape(10,12,8)
    rest=len(meta['slide'])-1;total=rest+meta['hold']+meta['leave']+meta['damage_delay']
    def val(n,p=0):return scene.raw(n,p+1)[p]
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field():run('mk_input_ready');scene.write('mk_input_raw',[0]*4);run('mk_simulated')
    def offset(age):return meta['slide'][age] if age<=rest else 0 if age<=rest+meta['hold'] else (age-rest-meta['hold'])*8
    def overlay(age,side,hits,percent):
        layer=np.zeros((128,160),np.uint8)
        for k,(n,a) in enumerate(((hits,age),(percent,age-meta['damage_delay']))):
            if a<=0 or (k==0 and a>rest+meta['hold']+meta['leave']):continue
            x=4-offset(a) if side else meta['right']+offset(a);strip=np.zeros((12,80),np.uint8)
            strip[:,16:]=words[k*12:k*12+12]
            if n>9:strip[:,:8]=digits[n//10]
            strip[:,8:16]=digits[n%10]
            for c in range(80):
                if 0<=x+c<160:layer[52+k*12:64+k*12,x+c]=strip[:,c]
        return layer
    def knock(t,kinds,points,no_combos=0,hits=None):
        """Enter real reactions before the previous one ends, then wait for getup."""
        reset(1);scene.write('mk_no_combos',[no_combos]);scene.write('mk_combo_message_age',[0])
        for k in kinds:
            run('mk_input_ready');scene.write('mk_input_raw',[0]*4);p=[0,0];p[t]=k+1;scene.store('mk_react_pending',p);run('mk_simulated')
            field()
        assert val('mk_combo_hits',t)==len(kinds)
        d=[0,0];d[t]=points;scene.write('mk_combo_damage',d)
        for n in range(200):
            assert val('mk_combo_message_age')==0,'message before the victim returned to normal'
            field()
            if not val('mk_combo_hits',t):break
        else:raise AssertionError('never returned to normal')
        assert val('mk_combo_damage',t)==0
    for t,points,kinds in ((1,62,(40,41,43)),(0,166,(40,41,40,41,40,41,40,41,40,41,43)),(1,9,(40,43))):
        knock(t,kinds,points);side=int(t==1);hits=len(kinds);percent=min(99,points*100//166)
        assert list(scene.raw('mk_combo_message',2))==[hits,percent],(list(scene.raw('mk_combo_message',2)),hits,percent)
        assert val('mk_combo_message_age')==1
        seen=set();last=1;shots=0
        while last:
            drawn=scene.capture();age=drawn.val('mk_banner_slide') if drawn.val('mk_banner')&64 else 0
            actual=screen(scene)[52:76]
            if age:
                assert drawn.val('mk_banner')==(64|side)
                layer=overlay(age,side,hits,percent)[52:76];seen.add(age)
                bad=int(((layer>0)&(actual!=layer)).sum());assert not bad,(t,age,'message pixels',bad)
                if age==rest+11 and not shots:save(scene,screen(scene),OUT/f'combo-message-{t}-{hits}.png');shots=1
            last=val('mk_combo_message_age') or int(age>0)
        assert len(seen)>20 and shots and max(seen)>total-3,(sorted(seen))
        # Both buffers must be clean again: no message pixel stays behind.
        for _ in range(3):scene.capture()
        background=scene.background();fighters=screen(scene)[52:76]
        assert (fighters[:,:8]==background[52:76,:8]).all() or (fighters[:,-8:]==background[52:76,-8:]).all(),'message left pixels behind'
        cases.append(dict(victim=t,hits=hits,percent=percent,drawn_steps=len(seen)))
    knock(1,(43,),40);assert val('mk_combo_message_age')==0,'one hit is not a combo'
    knock(1,(40,43),40,1);assert val('mk_combo_message_age')==0,'combos disabled'
    # A round cue owns these rows.
    knock(1,(40,43),40);assert val('mk_combo_message_age')==1
    scene.write('mk_round_state',[4]);field()
    assert val('mk_combo_message_age')==0 and val('mk_banner')==4
    scene.write('mk_round_state',[0])
    assert scene.raw('walk_missed',1)[0]==0,'video deadline missed'
    return dict(passed=True,cases=cases)
