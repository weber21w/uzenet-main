"""MKJOY ground button vectors, reverse scripts and turn control on the AVR.

Field zero is the first physical close/joystick wake. Source mframew sleeps
finish on the following wake; ordinary closes precede that wake's controller.
"""
import json,struct
from pathlib import Path
from native_fixture import Scene


def exercise(api,symbols,reset):
    scene=Scene(api,symbols);out=Path(__file__).resolve().parents[1]/'build/actors';data=json.loads((out/'ground.json').read_text());combat=json.loads((out/'combat.json').read_text())['fighters'];cases=[];desired=[0,0]
    def raw(n,c=1):return scene.raw(n,c)
    def val(n,p=0):return raw(n,2)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def write(n,v):scene.write(n,v)
    def run(n):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field():
        run('mk_input_ready');write('mk_input_raw',struct.pack('<HH',*desired));run('mk_simulated')
    def prepare(f=1):
        desired[:]=[0,0];reset(f);write('mk_x',[32,80]);write('mk_no_combos',[1]);write('mk_no_repell',[255])
    def until(fn,label,limit=80):
        for n in range(limit):
            field()
            if fn():return n+1
        raise AssertionError((label,{k:list(raw(k,2)) for k in ('mk_stance','mk_movement_step','mk_movement_done','mk_button_mode','mk_action')}))
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for slot,f in enumerate((1,2,3,5)):
        r=data['fighters'][slot]['states']
        for keys in (32|2,16|2,16|128|2):
            prepare(f);desired[0]=keys;field()
            assert val('mk_action')==1 and val('mk_strike_kind')==0,(f,keys,'ordinary vector must precede a new joystick posture',list(raw('mk_action',2)),list(raw('mk_strike_kind',2)))
            assert not val('mk_native_jump')
            cases.append(dict(fighter=f,test='new Down/Up/diagonal plus HP uses the prior standing button vector',keys=keys))
        for when in (1,5,6,7):
            prepare(f);desired[0]=32;field()
            for _ in range(1,when):field()
            desired[0]=34;field()
            assert bool(val('mk_action'))==(when>=7),(f,when,'duck button-enable boundary',val('mk_action'),val('mk_button_mode'))
            if when>=7:assert val('mk_action')==5 and val('mk_strike_kind')==4
            else:
                until(lambda:val('mk_button_mode')==2,'duck loop ready')
                assert not val('mk_action'),'a held ignored close autofired when duck enabled buttons'
                desired[0]=32;field();field();desired[0]=34;field();assert val('mk_action')==5
            cases.append(dict(fighter=f,test='duck disables ordinary closes through its end wake; fresh later close uses uppercut',field=when))
        prepare(f);desired[0]=32;field();desired[0]=0
        for n in range(1,7):field();assert val('mk_stance')==1,(f,n,'duck transition was steered before its sleep ended')
        field();assert val('mk_stance')==5 and val('mk_movement_step')==1
        for _ in range(1,6):field();assert val('mk_stance')==5
        field();assert val('mk_stance')==0 and val('mk_button_mode')==1
        assert word('native_walk_saved')&32767==r['5']['poses'][-1]
        cases.append(dict(fighter=f,test='released duck finishes its six-field startup, one loop wake, and six-field rise'))
        prepare(f);desired[0]=2048;until(lambda:val('mk_movement_done')==2,'standing block loop')
        assert val('mk_stance')==2 and val('mk_movement_step')==9
        desired[0]=0;field();assert val('mk_stance')==6
        for _ in range(1,8):field();assert val('mk_stance')==6
        field();assert val('mk_stance')==0 and val('mk_button_mode')==1
        assert word('native_walk_saved')&32767==r['6']['poses'][-1]
        cases.append(dict(fighter=f,test='standing block keeps its disabled vector and explicit two-picture eight-field unblock'))
        prepare(f);scene.duck(field,desired=desired);desired[0]=32|2048
        until(lambda:val('mk_stance')==3 and val('mk_movement_done')==2,'duck block loop')
        desired[0]=32;field();assert val('mk_stance')==7
        for _ in range(1,9):field();assert val('mk_stance')==7
        field();assert val('mk_stance')==1 and val('mk_button_mode')==2
        assert val('mk_movement_step')==6
        cases.append(dict(fighter=f,test='duck unblock runs all nine reverse-script fields then restores held duck and its vector'))
        prepare(f);write('mk_x',[80,32]);field()
        for age in range(6):
            assert val('mk_stance')==8 and val('mk_button_mode')==0
            assert val('attack_facing')==int(age>=4),(f,age,'turn flip must occur at native script command')
            field()
        assert val('mk_stance')==0 and val('mk_button_mode')==1 and val('attack_facing')==1
        cases.append(dict(fighter=f,test='standing turn sleeps six fields and flips on field four before returning to stance'))
        prepare(f);scene.duck(field,desired=desired);write('mk_x',[80,32]);field()
        assert val('mk_stance')==9 and val('mk_button_mode')==2
        desired[0]=34;field();assert val('mk_action')==5,'duck turn incorrectly disabled its live ordinary vector'
        cases.append(dict(fighter=f,test='crouch turn retains its live duck button vector'))
        prepare(f);scene.duck(field,desired=desired);desired[0]=32|2048
        until(lambda:val('mk_stance')==3 and val('mk_movement_done')==2,'block turn setup');write('mk_x',[80,32]);field()
        assert val('mk_stance')==9 and val('mk_button_mode')==0
        for _ in range(1,r['9']['length']):field();assert val('mk_stance')==9
        field();assert val('mk_stance')==3 and val('mk_movement_step')==1 and val('mk_button_mode')==0
        assert val('attack_facing')==1
        cases.append(dict(fighter=f,test='duck-block turn keeps buttons disabled and restarts native low-block startup',turn_fields=r['9']['length']))
        for keys,kind in ((2|1|512|256|2048,1),(2|512|256|2048,3),(2|512|2048,2),(2|2048,0)):
            prepare(f);desired[0]=keys;field()
            assert val('mk_action') in (1,2) and val('mk_strike_kind')==kind,(f,keys,'native simultaneous close priority',val('mk_strike_kind'),kind)
            cases.append(dict(fighter=f,test='ordinary simultaneous close priority is LP, LK, HK, HP, Block',keys=keys,kind=kind))
        prepare(f);scene.duck(field,desired=desired);desired[0]=33
        field();assert val('mk_action')==7 and val('mk_strike_kind')==11
        desired[0]=32;until(lambda:not val('mk_action'),'duck punch recovery')
        field();assert val('mk_stance')==1 and val('mk_button_mode')==2
        assert word('mk_dispatch_pose')==combat[slot]['normals'][11]['streams'][0][-1][0]
        desired[0]=34;field();assert val('mk_action')==5
        cases.append(dict(fighter=f,test='crouch-normal recovery returns directly to the live held-duck vector'))
        prepare(f);write('mk_x',[0,112]);desired[0]=512;field();desired[0]=0
        length=combat[slot]['normals'][2]['lengths'][0]
        until(lambda:val('mk_action_tick')==length-1,'kick last field')
        desired[0]=1;field();assert val('mk_action')==2 and val('mk_action_tick')==length and val('mk_no_block')==1,'last drawable kick field cleaned up early'
        desired[0]=0;field();assert not val('mk_action') and not val('mk_no_block'),'terminal wake did not finish kick'
        field();assert not val('mk_action'),'ignored last-field close autofired after return'
        desired[0]=1;field();assert val('mk_action')==1,'fresh close after terminal JOY_ENTRY wake refused'
        cases.append(dict(fighter=f,test='normal final picture retains locks; terminal wake rejects old close; next fresh close is live'))
        print(f'Native ground vectors/rise/unblock/turn control passed for fighter {f}',flush=True)
    prepare();desired[0]=32;field();desired[0]=32|64;field();assert val('mk_stance')==1 and val('mk_button_mode')==0
    desired[0]=2;field();assert val('mk_action')==11,'disabled ordinary vector incorrectly blocked MOVES special_xfer during duck startup'
    cases.append(dict(test='native special transfer can interrupt ordinary-button-disabled ground animation'))
    prepare();r=data['fighters'][0]['states'];write('mk_action',[14,0]);write('mk_button_mode',[0,1]);write('mk_stun',[1,0]);write('frozen_pose',struct.pack('<HH',r['1']['poses'][-1],0))
    desired[0]=32;field()
    assert not val('mk_action') and val('mk_stance')==1 and val('mk_button_mode')==2 and val('mk_movement_step')==6,'late thaw return lost the immediate low-posture JOY_ENTRY path'
    cases.append(dict(test='late thaw return enters held duck in the same field using its retained native height'))
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'ground control stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
