"""Source me_in_front/me_in_back events through actual native combat visits."""
import struct
from native_fixture import Scene


def exercise(api,symbols,reset):
    s=Scene(api,symbols);cases=[]
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p,key=0,other=0):run('mk_input_ready');k=[0,0];k[p]=key;k[1-p]=other;s.write('mk_input_raw',struct.pack('<HH',*k));run('mk_simulated')
    def setup(f,p,gap=180,mirror=False):
        reset(f,mirror);s.write('mk_round_wins',[0,0]);s.write('mk_match_done',[0]);s.write('mk_no_combos',[1]);s.write('mk_no_repell',[255])
        base=s.camera()>>16;points=[0,0];points[p]=(base+(220 if mirror else 100))<<16;points[1-p]=points[p]+(-gap if mirror else gap)*65536;s.place_roots(points);s.face_players()
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for f in (1,2,3,5):
        for p in (0,1):
            for key in (2,1,512,256):
                setup(f,p);s.write('mk_front_player',[1-p]);field(p,key)
                assert val('mk_front_player')==p,(f,p,key,'ground JOY/init_special attack did not claim front')
                for _ in range(4):field(p)
                assert val('mk_front_player')==p,'depth must persist through source sleeps'
                cases.append(dict(test='ground punch/kick moves actor to front and retains it',fighter=f,player=p,key=key))
            for key in (2048,16):
                setup(f,p);s.write('mk_front_player',[1-p]);field(p,key)
                assert val('mk_front_player')==1-p,(f,p,key,'block/jump must not invent a me_in_front call')
                cases.append(dict(test='standing block/upright jump preserves source priority',fighter=f,player=p,key=key))
            setup(f,p);field(p,2);field(p,other=2);field(p);field(p,2)
            assert val('mk_front_player')==1-p,'later opponent punch must claim front'
            for _ in range(20):
                age=val('mk_action_tick',p);field(p)
                if val('mk_action',p)==1 and val('mk_action_tick',p)<age:break
            else:raise AssertionError('standing punch chain did not re-enter JOY')
            assert val('mk_front_player')==p,'re-entered punch chain did not repeat me_in_front'
            cases.append(dict(test='queued standing punch chain reclaims front on native re-entry',fighter=f,player=p))
            for kind in range(4):
                for blocked in (False,True):
                    setup(f,p,gap=50);t=1-p;s.write('mk_front_player',[t])
                    pair('mk_action',p,8+(kind&1));pair('mk_action_tick',p,7);pair('mk_stance',p,4);pair('mk_launch_height',p,16);pair('jump_dx',p,24 if kind>=2 else 0)
                    field(p,other=2048 if blocked else 0)
                    assert val('mk_skill_step',p)==1,'native air contact fixture failed'
                    expected=p if kind==3 else t
                    assert val('mk_front_player')==expected,(f,p,kind,blocked,'only directional kick contact calls me_in_front')
                    cases.append(dict(test='MKSTAT air-contact depth distinction',fighter=f,player=p,kind=kind,blocked=blocked))
            setup(f,p,gap=38);field(p,1);assert val('mk_action',p)==10
            for age in range(21):
                if age:field(p)
                expected=1-p if f==2 and age>=17 else p
                assert val('mk_front_player')==expected,(f,p,age,'MKSLAM Sub-Zero me_in_back boundary')
            cases.append(dict(test='native throw owner front, Sub-Zero behind from wake17',fighter=f,player=p))
            setup(f,p);t=1-p;s.write('mk_front_player',[t]);s.write('mk_round_state',[1]);s.write('mk_round_tick',struct.pack('<H',29));s.write('mk_round_winner',[p]);words('mk_damage',t,100);pair('mk_ending_done',t,1)
            field(p);assert val('mk_round_state')==2 and val('mk_front_player')==p,'victory init_special must bring the winner forward'
            cases.append(dict(test='victory entry restores winner front priority',fighter=f,player=p))
    assert raw('__bss_end',16)==bytes([165])*16,'native priority stack guard overwritten'
    return dict(passed=True,cases=cases)
