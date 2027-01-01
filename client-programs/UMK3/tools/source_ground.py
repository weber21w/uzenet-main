"""MKJOY/MKSTAT ground transitions and MKGUYS stance timing.

Each emitted record is one native process sleep field. Turn scripts retain
ANI_FLIP exactly; crouch, standing block and duck block use their own rates.
This data is independent of the inherited MK1 movement tables.
"""
from source_combat import script
from functools import lru_cache


@lru_cache(None)
def stance_rates():
    """Use the checked UMK3 ochar table, including Cyrax's eight-field rate."""
    import re
    from source_object_flags import function
    text=function('MKGUYS.C','stance_setup')
    active=re.sub(r'/\*.*?\*/|//[^\n]*','',text,flags=re.S)
    assert 'init_anirate(stance_speeds[current_proc->pa8->ochar]);' in re.sub(r'\s+','',active)
    match=re.search(r'static\s+BYTE\s+stance_speeds\[\]\s*=\s*\{([^}]+)\}',active,re.S)
    assert match,'UMK3 stance rate table missing'
    rates=tuple(int(v.strip(),0) for v in match[1].split(',') if v.strip())
    assert len(rates)==26 and all(0<rate<=255 for rate in rates)
    return rates


def height_reference(fighters,characters):
    import struct
    from source_combat import check_executable
    exe=fighters[0].executable;base=check_executable(exe)
    offsets=struct.unpack_from('<15h',exe,0x80095e24-base+2048)
    native=[offsets[c] for c in characters]
    bitmap=[f.ground for f in fighters]
    translations=[a-b for a,b in zip(native,bitmap)]
    assert len(set(translations))==1,'height queries require a common coordinate origin'
    return dict(table='0x80095e24',native_offsets=native,bitmap_offsets=bitmap,
        global_ground_y=translations[0],
        authority='MKGUYS ground_ochar; MKANI highest_mpart; MKUTIL get_my_height; MKJOY JOY_ENTRY')

STATES={1:('duck',4,2),2:('standing-block',12,3),3:('duck-block',6,3),
        5:('rise',4,2),6:('standing-unblock',12,4),7:('duck-unblock',6,3),
        8:('turn',3,2),9:('duck-turn',5,2)}


def idle_loop(fighter):
    pos=fighter.u32(0);seen={};frames=[]
    for _ in range(512):
        if pos in seen:return frames,seen[pos]
        seen[pos]=len(frames);value=fighter.u32(pos);pos+=4
        if value==1:pos=fighter.u32(pos)
        elif value>15:frames.append(value)
        else:raise ValueError(('unsupported native stance command',value))
    raise ValueError('unterminated native stance loop')


def recipes(fighter,character):
    frames,loop=idle_loop(fighter)
    records={0:dict(name='stance',animation=0,rate=stance_rates()[character],
        frames=frames,loop=loop,entry='retain previous picture until first next_anirate wake',
        buttons='stance table; all ordinary face buttons and Block')}
    for state,(name,animation,rate) in STATES.items():
        events=script(fighter,animation,0,rate)
        assert all(dx==0 for _,_,dx,_ in events),'unhandled native ground root adjustment'
        if state in (5,7):events=list(reversed(events))
        elif state==6:
            # do_unblock_hi explicitly skips the third (held block) picture.
            assert len(events)==3;events=[events[1],events[0]]
        stream=[(pose,flip) for pose,ticks,_,flip in events for _ in range(ticks)]
        records[state]=dict(name=name,animation=animation,rate=rate,events=events,
            stream=stream,length=len(stream),
            buttons='preserve caller vector (duck live; duck-block disabled)' if state==9 else 'disabled during transition',
            after='duck last picture' if state==7 else 'hold last picture' if state in (1,2,3,9) else 'JOY_ENTRY')
    return records


def export(out,fighters,characters,maps,allocate):
    import struct,json
    heights=height_reference(fighters,characters)
    records=[];directories=[]
    for fighter,character,poses in zip(fighters,characters,maps):
        rules=recipes(fighter,character);directory=[];runtime={}
        for state in range(10):
            r=rules.get(state)
            if r is None:directory.append((0,0));continue
            if not state:
                assert r['loop']==0,'stance prefix needs a separate loop entry'
                stream=[(p,0) for p in r['frames'] for _ in range(r['rate'])]
            else:stream=r['stream']
            encoded=[poses[p]|(flip<<15) for p,flip in stream]
            address=allocate(struct.pack('<%dH'%len(encoded),*encoded))
            directory.append((address,len(encoded)));runtime[state]=dict(r,offset=address,length=len(encoded),poses=encoded)
        directories.append(allocate(b''.join(struct.pack('<IB',*r) for r in directory)))
        records.append(dict(character=character,states=runtime))
    (out/'psx_ground_assets.h').write_text('''/* Native MKJOY/MKSTAT sleeps; no inherited movement timings. */
#pragma once
typedef struct __attribute__((packed)){u32 offset;u8 length;} PsxGroundRule;
static const u8 psx_ground_animation[10] PROGMEM={0,4,12,6,22,4,12,6,3,5};
'''+ '#define PSX_GLOBAL_GROUND_Y '+str(heights['global_ground_y'])+'\n'+ 'static const u8 psx_idle_fields['+str(len(records))+'] PROGMEM={'+','.join(str(r['states'][0]['length']) for r in records)+'};\n'+ '#define psx_ground_directories 7\n')
    report=dict(source=['MKJOY.C JOY_ENTRY/JOY_STANCE_LOOP/JOY_DOWN/JOY_BACK_UP/JOY_BLOCK/JOY_DUCK_BLOCK',
        'MKSTAT.C do_block_hi/do_unblock_hi/turn_around/duck_turnaround',
        'MKANI.C mframew/backwards_ani/ANI_FLIP','MKGUYS.C stance_setup'],
        clock='native process sleeps, one record per video field',fighters=records,height_reference=heights,
        controls='Ordinary button-vector gating is separate from MOVES special_xfer; disabling buttons does not set PM_SPECIAL.')
    (out/'ground.json').write_text(json.dumps(report,indent=2)+'\n')
    report['directories']=directories
    return report
