"""Native drone_rfp animation cursors over the supplied PS1 heaps."""
import hashlib,re,struct
from source_object_flags import SOURCE,function
from source_combat import part_start,script,check_executable


def segment(fighter,cursor):
    """Execute only the commands actually present in these rapid-punch parts."""
    poses=[];seen=set()
    for _ in range(256):
        assert cursor not in seen,'Rapid punch animation loop did not yield END'
        seen.add(cursor);value=fighter.u32(cursor);cursor+=4
        if value==0:return poses,cursor
        if value==1:cursor=fighter.u32(cursor)
        else:
            assert value>15,('Unsupported rapid script command',value)
            poses.append(value)
    raise AssertionError('Unterminated rapid script')


def recover(fighter):
    plans=[]
    for low in (0,1):
        animation=14+low;cursor=fighter.u32(animation*4);attacks=[]
        for n in range(7):
            poses,cursor=segment(fighter,cursor)
            variant=low if n==0 else low|(2 if n&1 else 4)
            part=0 if n==0 else 1 if n&1 else 2
            expected=script(fighter,animation,part,3)
            assert len(poses)==3 and poses==[p for p,_,_,_ in expected]
            assert all(t==3 and not dx and not flip for _,t,dx,flip in expected)
            attacks.append(dict(variant=variant,poses=poses,next_cursor=cursor))
        retract=[]
        for part in (3,4):
            poses,end=segment(fighter,part_start(fighter,animation,part))
            expected=script(fighter,animation,part,3)
            assert len(poses)==(2 if part==3 else 1)
            assert poses==[p for p,_,_,_ in expected] and all(t==3 and not dx and not flip for _,t,dx,flip in expected)
            retract.append(dict(part=part,poses=poses,fields=len(poses)*3,end_cursor=end))
        plans.append(dict(low=low,animation=animation,strike=3 if low else 2,attacks=attacks,retract=retract))
    return plans


def source_contract():
    lo=function('MKDRONE.C','d_rapid_lo');hi=function('MKDRONE.C','d_rapid_hi');body=function('MKDRONE.C','drone_rfp')
    assert re.search(r'drone_rfp\(7,2,3,ANIM_LOPUNCH\)',lo)
    assert re.search(r'drone_rfp\(7,2,2,ANIM_HIPUNCH\)',hi)
    assert body.count('mframew(3);')==3 and body.count('process_sleep(current_proc->pdata.p_anirate);')==2
    assert body.count('strike_check_a0(pa8,pa2)==SYSTEM_CARRY_CLR || --pa0==0')==2
    mframe=function('MKANI.C','mframew');assert 'process_sleep(sleeptime);' in mframe and 'p_anirate' not in mframe
    return dict(maximum_contacts=7,pause_fields=2,frame_rate_fields=3,first_check_field=9,
                low_strike=3,high_strike=2,source_sha256={name:hashlib.sha256((SOURCE/name).read_bytes()).hexdigest() for name in ('MKDRONE.C','MKANI.C','MOVES.C','MKGUYS.H')},
                scope='Source process and supplied MK3 heap cursors; entry/exit dispatcher and shared sound RNG ordering remain separate work.')


def verify_retail(exe):
    base=check_executable(exe)
    checks={0x800562a8:0x34040007,0x800562ac:0x34050002,0x800562b0:0x34060003,
            0x800562b4:0x0c0158c2,0x800562b8:0x3407000f,0x800562bc:0x0c01707a,
            0x800562dc:0x34040007,0x800562e0:0x34050002,0x800562e4:0x34060002,
            0x800562e8:0x0c0158c2,0x800562ec:0x3407000e,0x800562f0:0x0c01707a,
            0x8005635c:0xa4450472,0x80056360:0x0c00ba7e,0x80056370:0x0c014ef3,
            0x80056380:0x0c014618,0x80056384:0x34040003,0x800563a8:0x0c013ec9,
            0x800563cc:0x0c014327,0x800563d4:0x08015914,
            0x800563e8:0x94440472,0x800563ec:0x0c009c80,
            0x800563f4:0x0c014618,0x800563f8:0x34040003,0x8005641c:0x0c013ec9,
            0x80056440:0x0c014327,0x80056448:0x0c014344,
            0x80056450:0x0c014344,0x80056458:0x0c014344,
            0x80056474:0x94440472,0x80056478:0x0c009c80,
            0x80056480:0x080158e0,0x80056488:0x0c014618}
    for address,expected in checks.items():
        actual=struct.unpack_from('<I',exe,address-base+2048)[0]
        assert actual==expected,(hex(address),hex(actual),hex(expected))
    return dict(executable='SCUS_94201',words={hex(a):hex(v) for a,v in checks.items()},
                authority='Supplied MK3 corroborates this shared process; it does not establish all UMK3 AI behavior.')
