"""MKANI jump script execution, landing pictures and MKJOY flip callbacks."""
import hashlib,json,re,struct
from pathlib import Path
from source_combat import check_executable
from source_object_flags import SOURCE,function

FIELDS=47
CALLBACK=0x8000
FLIP_WHOOSH_BASE=93


def verify(executable):
    check_executable(executable)
    flip=function('MKJOY.C','do_flip');callback=function('MKJOY.C','angle_jump_call');sound=function('MKJOY.C','next_flip_whoosh')
    flight=function('MKUTIL.C','flight_call');up=function('MKSTAT.C','do_jump_up')
    rate=function('MKANI.C','init_anirate');advance=function('MKANI.C','next_anirate')
    assert 'current_proc->a11=4;' in flip and 'SCY(0x8000),3,ani_flip' in flip
    assert 'current_proc->a11=12;' in sound
    assert sound.index('OID_P1')<sound.index('triple_sound(0x7)')<sound.index('triple_sound(0x6)')
    assert 'am_i_joy()==SYSTEM_CARRY_CLR' in callback and callback.index('return;')<callback.index('next_flip_whoosh();')
    assert flight.index('process_sleep(1);')<flight.index('((FUNC)current_proc->pdata.p_store4)();')<flight.index('next_anirate();')<flight.index('while(obj->oypos.u.intpos<')
    assert up.index('((ADDRESS *)current_proc->pa9)++;')<up.index('flight_call(') and 'UP_GRAV,4,-1' in up
    assert 'p_anicount=(anispeed != NEVER_ANI) ? 1: anispeed;' in rate
    assert 'p_anicount==0' in advance and 'p_anicount=current_proc->pdata.p_anirate;' in advance and 'GET_LONG(current_proc->pa9) !=ANI_END' in advance
    for name in ('do_flip_punch','do_flip_kick','air_strike'):
        body=function('MKSTAT.C',name)
        assert 'next_flip_whoosh' not in body and 'current_proc->pdata.p_store4=NULL;' in body
    angled=function('MKSTAT.C','angle_jump_land_jsrp');upright=function('MKSTAT.C','jump_up_land_jsrp')
    assert 'get_char_ani(ANIM_TABLE1,ANIM_FFLIP);' in angled and 'process_sleep(3);' in angled
    assert upright.count('process_sleep(3);')==2 and 'current_proc->pa9=current_proc->a10;' in upright
    header=(SOURCE/'MKGUYS.H').read_text()
    for name,value in [('ANIM_JUMPUP',22),('ANIM_FFLIP',26),('ANIM_BFLIP',27)]:
        assert int(re.search(r'#define\s+'+name+r'\s+(0x\w+)',header)[1],16)==value
    pattern=struct.pack('<8H',348,349,346,353,354,403,0x8194,0x8195)
    assert executable.count(pattern)==1
    offset=executable.index(pattern);assert offset-2048+0x80010000==0x800974e0
    labels=(SOURCE/'MK3SND.H').read_text()
    for name,value in [('TS_WHOOSH1',404),('TS_WHOOSH3',405)]:assert int(re.search(r'#define\s+'+name+r'\s+(\d+)',labels)[1])==value
    return dict(source=['MKJOY do_flip/angle_jump_call/next_flip_whoosh','MKUTIL flight_call','MKANI init_anirate/next_anirate/do_next_a9_frame','MKSTAT do_jump_up/air_strike/jump_up_land_jsrp/angle_jump_land_jsrp'],
        callback_wakes=[4,16,28,40],human_only=True,air_strike_supersedes_callback=True,
        player_events=[405,404],player_labels=['TS_WHOOSH3','TS_WHOOSH1'],triple_table='0x800974e0',
        source_hashes={n:hashlib.sha256((SOURCE/n).read_bytes()).hexdigest() for n in ['MKJOY.C','MKUTIL.C','MKANI.C','MKSTAT.C','MKGUYS.H','MK3SND.H']})


def script(fighter,animation):
    start=pos=fighter.u32(animation*4);frames=[];seen={}
    for _ in range(64):
        if pos in seen:return dict(start=start,frames=frames,loop=seen[pos])
        seen[pos]=len(frames);word=fighter.u32(pos);pos+=4
        if word==0:return dict(start=start,frames=frames,loop=None)
        if word==1:pos=fighter.u32(pos)
        else:
            assert word>15,('Unexpected command in native jump script',animation,word)
            frames.append(word)
    raise AssertionError('Jump script did not end or loop')


def poses(fighter,kind,end):
    """Execute native anirate wakes; landing replaces the last flight picture."""
    assert kind in (0,1,2) and end in (39,40)
    animation=22 if not kind else 25+kind
    table=script(fighter,animation)
    assert len(table['frames'])==(8 if kind else 3) and table['loop']==(1 if kind else None)
    pos=table['start']+(0 if kind else 4);rate=3 if kind else 4;count=1;picture=None
    landing=fighter.animation(26 if kind else 22)
    result=[None]
    for wake in range(1,FIELDS):
        if wake>=end:
            result.append(landing[0 if kind or wake>=end+3 else 1]);continue
        count-=1
        if not count:
            count=rate
            if fighter.u32(pos):
                for _ in range(16):
                    word=fighter.u32(pos);pos+=4
                    if word==1:pos=fighter.u32(pos)
                    else:
                        assert word>15,('Unexpected animation command',animation,word)
                        picture=word;break
                else:raise AssertionError('Jump animation did not reach a picture')
        assert picture is not None
        result.append(picture)
    return result


def callback_wakes(end):
    counter=4;result=[]
    for wake in range(1,end+1):
        counter-=1
        if not counter:result.append(wake);counter=12
    return result


def export(out,executable,sources,maps,allocate):
    proof=verify(executable);rows=[];scripts=[]
    assert len(sources)==len(maps)==8
    for fighter,mapping in zip(sources,maps):
        scripts.append({str(n):script(fighter,n) for n in (22,26,27)})
        for kind in range(3):
            for end in (40,39):
                sounds=set(callback_wakes(end)) if kind else set()
                for age,raw in enumerate(poses(fighter,kind,end)):
                    pose=0x7fff if raw is None else mapping[raw]
                    assert 0<=pose<0x8000
                    rows.append(pose|(CALLBACK if age in sounds else 0))
    data=struct.pack('<'+'H'*len(rows),*rows);address=allocate(data)
    report=dict(proof,table=dict(offset=address,bytes=len(data),fields=FIELDS,record_bytes=2,callback_bit=CALLBACK,order='fighter,kind0upright/1forward/2backward,end40/39,age'),scripts=scripts,
        routing='Existing idle-lane animation-effect helper; voices and announcers retain priority. Two effect lanes can drop callbacks when both are occupied.')
    (out/'jump-poses.json').write_text(json.dumps(report,indent=2)+'\n')
    return address
