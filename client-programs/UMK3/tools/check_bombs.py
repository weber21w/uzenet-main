"""Independent Cyrax children: creation physics, native limit and dud recovery."""
import json,struct
from native_picture import asset_dir
from native_fixture import Scene


def exercise(api,symbols,reset):
    out=asset_dir();s=Scene(api,symbols);cases=[];meta=json.loads((out/'bomb.json').read_text())
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0,signed=False):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little',signed=signed)
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.store(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.store(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p,key=0,other=0):
        run('mk_input_ready');keys=[0,0];keys[p]=key;keys[1-p]=other;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def bombs():return [struct.unpack_from('<hhHHBBB',raw('mk_bomb',22),n*11) for n in (0,1)]
    def setup(p,mirror,fraction=0):
        reset(4,mirror);s.store('mk_bomb',bytes(22));s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1]);s.store('mk_dispatch_first',[p]);words('mk_jump_fraction',p,fraction)
        base=s.camera()>>16;points=[0,0];points[p]=(base+(250 if mirror else 60))*65536+63001;points[1-p]=points[p]+(-180 if mirror else 180)*65536;s.place_roots(points);s.face_players()
        pair('mk_action',1-p,14);pair('mk_stun',1-p,250);words('mk_prop_y',1-p,-500);pair('mk_launch_height',1-p,255)
        for _ in range(40):field(p,256)
    def command(p,mirror,full=True):
        run('mk_input_ready');words('motion_history',p,(0x33 if mirror else 0x11) if full else (0x11 if mirror else 0x33));pair('motion_total',p,0)
        keys=[0,0];keys[p]=768;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
        assert val('mk_action',p)==11 and val('mk_strike_kind',p)==(14 if full else 13),'physical LK-held/HK close did not enter bomb producer'
        assert val('mk_action_tick',p)==1
    def released(p):
        for _ in range(8):field(p,256)
        assert val('mk_action_tick',p)==9
    def finish(p,length):
        while val('mk_action',p)==11:
            age=val('mk_action_tick',p);field(p,256)
            if not val('mk_action',p):assert age==length,('native bomb return wake',age,length)
        # JOY_ENTRY sleeps before its ordinary vector opens.
        field(p,256);field(p,256)
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for p in (0,1):
     for mirror in (False,True):
      for full in (False,True):
        fraction=65535 if full else 0
        setup(p,mirror,fraction);command(p,mirror,full);origin=s.q16(p)+(48<<16);gap=abs((s.q16(p)>>16)-(s.q16(1-p)>>16));released(p)
        b=bombs()[0];speed=(gap<<16)>>(5 if full else 6);x=origin+(-speed if mirror else speed);y=34-meta['ground']
        assert b[:4]==(x>>16,y,x&65535,speed>>8),(p,mirror,full,'creation must move X without advancing vertical gravity',b,x,y)
        assert b[4:6]==(2,int(mirror)|(p<<1))
        expected_path=max(i for i,t in enumerate(meta['fraction_thresholds']) if fraction>=t)
        assert b[6]==expected_path,'bomb lost the caster full native Y fraction'
        assert not val('mk_projectile',p),'bomb consumed normal projectile PID'
        clangs=[];effects=word('audio_effects')
        for n,(dy,flags) in enumerate(meta['paths'][expected_path][1:],1):
            field(p,256);y+=dy
            if flags&3<3:x+=(-1 if mirror else 1)*(speed>>(flags&3))
            b=bombs()[0]
            assert b[:3]==(x>>16,y,x&65535),(p,mirror,full,n,'independent bomb path/fraction',b,x,y)
            if flags&16:clangs.append(val('audio_sfx_last'))
            assert word('audio_effects')-effects==int(bool(flags&16)),(p,mirror,n,'landing sound timing')
            effects=word('audio_effects')
        assert clangs==[64,63,64],clangs
        # Explosion is created now; bgravb sleeps before its first strike.
        field(p);assert word('audio_effects')==effects+1 and val('audio_sfx_last')==59
        assert not word('mk_hits',p),'explosion creation incorrectly struck immediately'
        for _ in range(5):field(p)
        assert bombs()[0][4]>meta['fields']+1+5,'five missed native blast checks did not end collision process'
        cases.append(dict(test='mid/full independent creation, every native bounce/wait field, fractional X, clangs and five blast sleeps',player=p,mirror=mirror,full=full))
      setup(p,mirror);command(p,mirror);released(p);finish(p,38)
      command(p,mirror,False);released(p);finish(p,38)
      assert all(b[4] and not b[5]&4 for b in bombs()),'two independent bombs did not remain live'
      before=bombs();command(p,mirror);released(p)
      assert val('mk_prop_ready',p)&32,'third global bomb must take native dud branch after opening'
      assert all(b[4] and b[3]==old[3] for b,old in zip(bombs(),before)),'denied producer overwrote an older bomb'
      finish(p,34)
      cases.append(dict(test='two live bombs; third producer opens, creates no child, holds18 and closes at34',player=p,mirror=mirror))
      setup(p,mirror);command(p,mirror);released(p);finish(p,38)
      command(p,mirror,False);released(p);finish(p,38)
      field(p);field(p) # Release LK for two closes before the new net LK edge.
      run('mk_input_ready');words('motion_history',p,0x11 if mirror else 0x33);pair('motion_total',p,0)
      keys=[0,0];keys[p]=256;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
      assert val('mk_action',p)==11 and not val('mk_strike_kind',p),'two bomb children incorrectly block independent net'
      for _ in range(8):field(p)
      assert val('mk_projectile',p)==15 and all(b[4] for b in bombs()),'net did not coexist with both older bombs'
      cases.append(dict(test='net normal PID coexists with two older independent bomb children',player=p,mirror=mirror))
      print('Native independent bombs passed',p,mirror,flush=True)
    assert raw('__bss_end',16)==bytes([165])*16,'independent bomb stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
