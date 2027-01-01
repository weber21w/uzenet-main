"""Actual AVR r_net: native sleep order, live direction, early exit and air tail."""
import json,struct
from native_fixture import Scene
from native_picture import asset_dir
from psx_assets import Disc,Fighter
from pathlib import Path


def exercise(api,symbols,reset):
    s=Scene(api,symbols);out=asset_dir();cases=[]
    meta=json.loads((out/'reactions.json').read_text())
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.store(n,b)
    def word(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.store(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p):
        run('mk_input_ready');keys=[0,0];keys[p]=2048;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def y(p):return int.from_bytes(raw('mk_prop_y',4)[p*2:p*2+2],'little',signed=True)*65536+int.from_bytes(raw('mk_jump_fraction',4)[p*2:p*2+2],'little')
    def pose(p):return int.from_bytes(raw('react_pose',4)[p*2:p*2+2],'little')
    d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
    try:f=Fighter(d.get('ROBO2/ROBO2.BIN'),d.get('MK3.EXE'));stumble=f.animation(32,part=1);down=f.animation(30)
    finally:d.file.close()
    # Exported IDs map raw supplied disc pictures to the compact native ABI.
    frames=meta['fighters'][5]['frames']
    def pid(p):return frames[str(p)] if isinstance(frames,dict) else frames.index(p)
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for p in (0,1):
     for mirror in (False,True):
      for gap in (40,200):
       for airborne in (False,True):
        reset(4,mirror);s.store('mk_bomb',bytes(22));s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1]);s.store('mk_dispatch_first',[p])
        base=s.camera()>>16;points=[0,0];points[p]=(base+(255 if mirror else 55))*65536+63001;points[1-p]=points[p]+(-gap if mirror else gap)*65536;s.place_roots(points);s.face_players()
        pair('mk_action',p,14);pair('mk_stun',p,250);word('frozen_pose',p,17);word('mk_prop_y',p,-40 if airborne else 0);word('mk_jump_fraction',p,63001)
        pair('mk_combo_hits',p,2);pair('mk_unthrowable',p,1);pair('mk_react_pending',p,60)
        before=s.q16(p);field(p)
        assert val('mk_reaction',p)==60 and not val('mk_react_age',p)
        assert (val('mk_combo_hits',p),val('mk_unthrowable',p),val('mk_no_block',p))==(2,0,1),'r_net contact flags/hit counter'
        assert pose(p)==17,'net must retain the pre-hit image through first sleep'
        expected_y=(-40 if airborne else 0)*65536+63001
        assert y(p)==expected_y,'net quantized the airborne full16.16 origin'
        expected=before+(-1 if s.q16(1-p)>before else 1)*(0x26666-0x1999)
        assert s.q16(p)==expected,('net creation velocity',p,mirror,s.q16(p),expected)
        stopped=None
        for age in range(1,113):
            before=s.q16(p);side=-1 if s.q16(1-p)>before else 1
            if stopped is None and (age==80 or (age>=42 and abs((before>>16)-(s.q16(1-p)>>16))<=52)):stopped=age
            field(p)
            if stopped is not None and age==stopped+32:break
            assert val('mk_reaction',p)==60 and val('mk_react_age',p)==age,(p,mirror,gap,airborne,age,'capture ended at wrong wake',val('mk_reaction',p),val('mk_react_age',p),stopped)
            assert pose(p)==pid(stumble[((age-1)//4)%len(stumble)]),(p,age,'net sleep animation',pose(p))
            expected=before if stopped is not None else before+side*(0x26666-0x1999*(age+1))
            assert s.q16(p)==expected,(p,mirror,gap,age,'native live pull direction/friction/stop',s.q16(p),expected)
            assert y(p)==expected_y
        assert stopped is not None
        assert (gap==200 and stopped==80) or (gap==40 and stopped<80),(gap,stopped)
        if airborne:
            assert val('mk_reaction',p)==57 and val('react_edge',p)&64,'air release lost ACT_CAUGHT_NET'
            yy=expected_y+0x6ccc;assert y(p)==yy,'flight must integrate gravity on creation field'
            for age in range(1,40):
                landed=yy>>16>=0;field(p)
                if landed:
                    assert not val('mk_reaction',p) and (y(p)>>16)==0,'net air tail must exit at floor without land/getup'
                    break
                yy+=(age+1)*0x6ccc
                assert y(p)==yy,(p,mirror,age,'air net tail full fractional gravity',y(p),yy)
                assert pose(p)==pid(down[min((age-1)//5,len(down)-1)]),'air tail anirate5'
            else:raise AssertionError('net air tail never landed')
        else:assert not val('mk_reaction',p),'ground net did not return after32 still sleeps'
        assert val('mk_combo_hits',p)==0,'reaction_exit must clear completed combo'
        cases.append(dict(player=p,mirror=mirror,gap=gap,airborne=airborne,stop=stopped))
        print('Native net capture passed',cases[-1],flush=True)
    assert raw('__bss_end',16)==bytes([165])*16,'net stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
