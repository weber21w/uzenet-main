"""A no-collision target must not cancel the caster's slave-root updates.

MKZAP lk_prezap treats strike_check returning no hit normally: it still
matches/advances the next slave before sleeping four more fields.
"""
import struct
from native_fixture import Scene


def exercise(api,symbols,reset):
    s=Scene(api,symbols);cases=[]
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0,signed=False):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little',signed=signed)
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for p in (0,1):
        for mirror in (False,True):
            for low in (False,True):
                for first in (p,1-p):
                    reset(5,mirror);t=1-p
                    for n in ('mk_fighter','mk_roster','oldfighter'):pair(n,t,3)
                    s.write('mk_dispatch_first',[first]);s.write('mk_throw_owner',[0]);s.write('mk_no_combos',[1])
                    lo,hi=s.bounds();middle=(lo+hi)//2;points=[0,0];points[p]=middle+(110 if mirror else -110)*65536;points[t]=middle+(-110 if mirror else 110)*65536
                    s.place_roots([q+(48<<16) for q in points]);s.face_players()
                    words('motion_history',p,0x33 if mirror else 0x11);pair('motion_age',p,33);pair('motion_total',p,1)
                    start=12 if low else 16
                    for age in range(start+9):
                        run('mk_input_ready');keys=[0,0]
                        if age==0:keys[p]=1 if low else 2
                        if age==start-6:
                            words('motion_history',t,0x332 if mirror else 0x112);pair('motion_age',t,33);pair('motion_total',t,1)
                            api.command(f'WRITE_MEM SRAM {(symbols["walk_cache"]+122+t)&4095} 1');keys[t]=512
                        if age in (start,start+4,start+8):
                            points=[s.q16(i)+(48<<16) for i in (0,1)];points[p]+=(-2 if mirror else 2)*65536;s.place_roots(points)
                        s.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
                        if age in (start,start+4,start+8):
                            assert val('mk_action',p)==11 and not val('mk_projectile',p),'immune target caused a premature fireball transfer'
                            if age>start or first==t:
                                collision=int.from_bytes(raw('prop_frame',32)[t*16+14:t*16+16],'little')
                                assert collision&0x2000,'fixture did not exercise a live native M_NOCOL target'
                            expected=(s.q16(p)>>16)+48+((-23 if mirror else 23) if low else 0)
                            assert word('mk_cast_x',p,True)==expected,(p,mirror,low,first,age,'M_NOCOL skipped slave root matching',word('mk_cast_x',p,True),expected)
                            assert word('mk_cast_y',p,True)==-113+(40 if low else 0),'slave vertical origin changed under M_NOCOL'
                            assert word('mk_cast_fraction',p)==s.q16(p)&65535,'slave match lost caster fractional X'
                    assert word('mk_hits',p)==0 and word('mk_hits',t)==0,'separated processes made an unexpected strike'
                    cases.append(dict(test='native high/low growing-fireball slave matches continue against bicycle M_NOCOL',player=p,mirror=mirror,low=low,first=first))
    assert raw('__bss_end',16)==bytes([165])*16,'no-collision cast stack guard overwritten'
    return dict(passed=True,cases=cases)
