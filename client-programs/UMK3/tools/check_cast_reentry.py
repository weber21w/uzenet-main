"""Native unguarded cast startup while the previous free projectile advances."""
import json,struct
from pathlib import Path
from native_fixture import Scene
from source_movement import flight


def exercise(api,symbols,reset):
    s=Scene(api,symbols);cases=[]
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0,signed=False):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little',signed=signed)
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def ready():run('mk_input_ready')
    def sim(p,key=0):keys=[0,0];keys[p]=key;s.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def field(p):ready();sim(p)
    # fighter, variant, history, raw button, slave-creation field, X/Y offset
    variants=[(1,0,0x23,2,3,0,0),(2,0,0x21,1,9,38,47),(3,0,0x21,1,12,0,0),
        (5,0,0x11,2,12,0,0),(5,12,0x11,1,12,23,40),(5,16,0x11,2,8,32,-34)]
    out=Path(__file__).resolve().parents[1]/'build/actors';grounds={x['engine_slot']:x['ground'] for x in json.loads((out/'reactions.json').read_text())['fighters']}
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for p in (0,1):
        for f,variant,history,button,creation,dx,dy in variants:
            reset(f);t=1-p;s.write('mk_no_combos',[1]);s.write('mk_no_repell',[255]);s.write('mk_throw_owner',[0]);base=s.camera()>>16;points=[0,0];points[p]=(base+100)*65536+10001;points[t]=points[p]+180*65536;s.place_roots(points);s.face_players()
            pair('mk_action',t,14);pair('mk_stun',t,250);words('mk_prop_y',t,-500);pair('mk_launch_height',t,255)
            ready();position=0
            if variant==16:
                position=flight()[9];pair('mk_native_jump',p,1);pair('mk_stance',p,4);pair('mk_movement_step',p,10);pair('mk_native_y',p,position>>16);pair('mk_jump_fields',p,40)
            old=(base+280)*65536+12345;pair('mk_projectile',p,f+1);pair('mk_projectile_age',p,8);pair('mk_projectile_flip',p,1);words('mk_projectile_x',p,old>>16);words('shot_fraction',p,old);words('mk_projectile_y',p,-300)
            words('motion_history',p,history);pair('motion_age',p,27);pair('motion_total',p,0);sim(p,button)
            assert val('mk_action',p)==11 and val('mk_strike_kind',p)==variant,(f,p,variant,'native command incorrectly waited for old projectile to leave')
            vx=0x80000 if f==2 else 0x66666
            for age in range(creation+2):
                if age:field(p)
                expected=old-(age+1)*vx
                actual=(word('mk_projectile_x',p,True)<<16)+word('shot_fraction',p)
                assert val('mk_projectile',p)==f+1 and val('mk_projectile_flip',p)==1 and actual==expected,(f,p,variant,age,'forming cast corrupted older free projectile root, fraction or facing',actual,expected)
                assert word('mk_projectile_y',p,True)==-300,'forming cast overwrote free projectile elevation'
                if age>=creation:
                    assert word('mk_cast_x',p,True)==(s.q16(p)>>16)+48+dx,'forming slave did not retain its own matched X'
                    assert word('mk_cast_y',p,True)==-grounds[f]+(position>>16)+dy,'forming slave did not retain its own native Y'
                    assert word('mk_cast_fraction',p)==s.q16(p)&65535,'forming slave lost full caster X fraction'
            if variant==16:
                field(p);field(p);ready()
                points=[s.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+90*65536;s.place_roots(points);words('mk_prop_y',t,(position>>16)-34);pair('mk_launch_height',t,80);sim(p)
                expected=old-13*vx;actual=(word('mk_projectile_x',p,True)<<16)+word('shot_fraction',p)
                assert word('mk_hits',p)==1 and val('mk_action_tick',p)==21,'new forming projectile did not take its early-hit recovery'
                assert val('mk_projectile',p)==6 and val('mk_projectile_flip',p)==1 and actual==expected,'early forming hit deleted or redirected the older free projectile'
                cases.append(dict(test='early forming hit leaves the older free projectile alive and unchanged',player=p))
            cases.append(dict(test='native cast starts while older projectile keeps independent position/facing/fraction',fighter=f,player=p,variant=variant))
    assert raw('__bss_end',16)==bytes([165])*16,'cast reentry stack guard overwritten'
    return dict(passed=True,cases=cases)
