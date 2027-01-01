"""Native cooldown ownership, angled block contacts and net release on AVR."""
import json,struct
from native_picture import asset_dir
from native_fixture import Scene


def exercise(api,symbols,reset):
    out=asset_dir();s=Scene(api,symbols);cases=[]
    casts=json.loads((out/'casts.json').read_text())['fighters'][5]
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little')
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.store(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.store(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def ready():run('mk_input_ready')
    def sim(p,key=0,other=0):
        keys=[0,0];keys[p]=key;keys[1-p]=other;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def field(p,key=0,other=0):ready();sim(p,key,other)
    def setup(f,p,mirror):
        reset(f,mirror);s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1]);s.store('mk_dispatch_first',[p])
        base=s.camera()>>16;points=[0,0];points[p]=(base+(210 if mirror else 100))*65536;points[1-p]=points[p]+(-50 if mirror else 50)*65536
        s.place_roots(points);s.face_players()
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for f in (4,7,2):
      for p in (0,1):
       for mirror in (False,True):
        for angled in (False,True):
         for kick in (False,True):
            setup(f,p,mirror);t=1-p
            pair('mk_action',p,9 if kick else 8);pair('mk_action_tick',p,7);pair('mk_stance',p,4);pair('mk_launch_height',p,16)
            pair('jump_dx',p,(-24 if mirror else 24)&255 if angled else 0)
            ready();stamp=word('mk_input_clock');words('mk_clone_stamp',t,123);words('mk_clone_stamp',p,321)
            sim(p,other=2048)
            assert word('mk_blocks',t)==1,(f,p,mirror,angled,kick,'air attack did not connect against guard',val('mk_action',p))
            expected=stamp if angled and f in (4,7) else 123
            assert word('mk_clone_stamp',t)==expected,(f,p,mirror,angled,kick,'wrong blocked-flip timestamp owner/value',word('mk_clone_stamp',t),expected)
            assert word('mk_clone_stamp',p)==321,'blocked attacker timestamp was changed'
            field(p,other=2048)
            assert word('mk_clone_stamp',t)==expected,'hit-pause replayed blocked-flip timestamp'
            cases.append(dict(test='angled air punch/kick stamps only Cyrax/Stryker defender; upright attack and Sub-Zero decoy timer stay independent',fighter=f,player=p,mirror=mirror,angled=angled,kick=kick))
      print('Native blocked-flip cooldown ownership passed',f,flush=True)
    for p in (0,1):
     for mirror in (False,True):
      for interrupted in (False,True):
        setup(4,p,mirror);t=1-p
        # Keep the released net away from the opponent throughout this check.
        pair('mk_action',t,14);pair('mk_stun',t,250);words('mk_prop_y',t,-500);pair('mk_launch_height',t,255)
        ready();words('motion_history',p,0x11 if mirror else 0x33);pair('motion_total',p,0)
        sim(p,256)
        assert val('mk_action',p)==11 and val('mk_action_tick',p)==1 and word('mk_zap_stamp',p)==0,'net must open chest before stamping timer'
        for age in range(1,casts['release']+2):
            ready()
            if interrupted and age==3:pair('mk_react_pending',p,14)
            stamp=word('mk_input_clock');sim(p)
            if interrupted or age<casts['release']:
                assert word('mk_zap_stamp',p)==0 and not val('mk_projectile',p),(p,mirror,interrupted,age,'windup or cancelled windup stamped/spawned net')
            elif age==casts['release']:
                assert word('mk_zap_stamp',p)==stamp and val('mk_projectile',p)==15,(p,mirror,age,'net timer must start at native producer release')
                release_stamp=stamp
            else:assert word('mk_zap_stamp',p)==release_stamp,'live net replayed producer timestamp'
        cases.append(dict(test='net timestamp starts after chest-open and never starts after interrupted windup',player=p,mirror=mirror,interrupted=interrupted,release=casts['release']))
    assert raw('__bss_end',16)==bytes([165])*16,'cooldown stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
