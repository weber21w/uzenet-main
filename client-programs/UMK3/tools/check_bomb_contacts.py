"""A floor bomb's first slept strike hits each native hurtbox and ignores guard."""
import json,struct
from native_fixture import Scene
from native_picture import asset_dir
from source_geometry import strike_geometry


def exercise(api,symbols,reset):
    s=Scene(api,symbols);out=asset_dir();cases=[]
    fighters=json.loads((out/'reactions.json').read_text())['fighters'];bomb=json.loads((out/'bomb.json').read_text())
    r=json.loads((out/'extended.json').read_text())['fighters'][5]['strikes'][4]
    left,_,top,width,height,*_=strike_geometry(r['box'],r['flags'],0,0)
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little')
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.store(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.store(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(t,guard):run('mk_input_ready');keys=[0,0];keys[t]=2048 if guard else 0;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    for f in fighters:
     for p in (0,1):
      for guard in (False,True):
        reset(4);t=1-p;s.store('mk_bomb',bytes(22));pair('mk_fighter',t,f['engine_slot']);pair('mk_roster',t,f['engine_slot']);s.store('mk_no_repell',[255]);s.store('mk_dispatch_first',[p])
        origin=(s.camera()>>16)+80;points=[0,0];points[p]=origin*65536;points[t]=(origin+160)*65536;s.place_roots(points);s.face_players()
        pair('mk_action',t,14);pair('mk_stun',t,250);words('frozen_pose',t,0);words('mk_prop_y',t,0);pair('mk_no_block',t,0)
        l,_,right,_=f['bounds'][0]
        # The defender faces left. Center the blast on its actual native
        # multipart extents, including transparent source margins.
        center=origin+160+(-right-l)//2;x=center-left-width//2
        s.store('mk_bomb',struct.pack('<hhHHBBB',x,-17,63001,0,bomb['fields']+1,p<<1,0)+bytes(11))
        field(t,guard);assert not word('mk_hits',p),'blast creation struck before its first process_sleep'
        field(t,guard)
        assert word('mk_hits',p)==1 and not word('mk_blocks',t),'r_robo_bomb must execute even when guarded'
        assert word('mk_damage',t)==(18*100+83)//166 and val('mk_reaction',t)==61,('native floor bomb damage/reaction',f['engine_slot'],p,guard,word('mk_damage',t),val('mk_reaction',t))
        assert raw('mk_bomb',22)[9]&4,'successful bomb collision child was not spent'
        for _ in range(4):field(t,guard)
        assert word('mk_hits',p)==1,'one blast hit its victim more than once'
        cases.append(dict(victim=f['engine_slot'],owner=p,guard=guard))
    return dict(passed=True,cases=cases)
