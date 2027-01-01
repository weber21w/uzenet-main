"""Native ANIM_RUN commands; retain its warmup, loop entry and footstep calls."""
RUN_RATES=(3,3,3,4,3,6,3,6)  # MKJOY run_setup: Kano/Sub-Zero/Sonya/Liu/Sektor/Cyrax/Stryker/Smoke.
RUN_FIELDS=50  # Setup, 48 drains, and the final zero-energy wake.
RUN_VOICE_BASE=75
FOOTSTEP_BASE=82


def voice_group(name):
    """Resolve a group_sound table using the source's character groups."""
    import re
    from pathlib import Path
    root=Path(__file__).resolve().parents[1]/'build/reference/umk3/src'
    text=re.sub(r'/\*.*?\*/|//[^\n]*','',(root/'MKSOUND.C').read_text(),flags=re.S)
    def table(name):return [s.strip() for s in re.search(r'\b'+name+r'\[\]\s*=\s*\{([^}]+)\}',text)[1].split(',') if s.strip()]
    groups={n:int(v) for n,v in re.findall(r'^#define\s+(GP_\w+)\s+(\d+)',(root/'MKSOUND.H').read_text(),re.M)}
    voices=table(name);assert voices[0]=='1'
    native=(0,4,1,13,7,8,5,14)
    indices=[groups[table('ochar_voice_groups')[n]] for n in native]
    return dict(voices=[None if v.lower()=='0xffff' else v for v in voices[1:8]],groups=indices)


def reachable_voices(rule,base):
    """Audible groups actually reachable by the fixed supported roster."""
    return sorted({base+group for group in rule['groups'] if rule['voices'][group] is not None})


def audio():
    """Resolve group_sound(7) from the source's actual voice-group tables."""
    return dict(**voice_group('gs_run'),footsteps=['RSND_FS'+str(n) for n in range(1,5)])


def script(fighter):
    address=pos=fighter.u32(62*4);seen={};frames=[];steps=[]
    for _ in range(512):
        if pos in seen:
            return dict(address=address,frames=frames,loop_start=seen[pos],footsteps=steps)
        seen[pos]=len(frames);value=fighter.u32(pos);pos+=4
        if value==1:
            pos=fighter.u32(pos)
        elif value==6:
            callback=fighter.u32(pos);pos+=4
            assert callback==8,('Run callback is not MKANI rsnd_footstep',callback)
            steps.append(len(frames))
        else:
            assert value>15,('Run root/image command needs an explicit implementation',value)
            frames.append(value)
    raise ValueError('Native Run script did not loop')


def image(script,wake,rate):
    """init_anirate keeps the entry picture until the first next_anirate."""
    if not wake:return None
    cursor=(wake-1)//rate;count=len(script['frames']);loop=script['loop_start']
    if cursor>=count:cursor=loop+(cursor-loop)%(count-loop)
    return script['frames'][cursor]


def fields(script,rate,group):
    """Expand native animation sleeps offline; no animation clock in the ISR."""
    rows=[(0x7fff,RUN_VOICE_BASE+group)]
    for wake in range(1,RUN_FIELDS):
        cursor=(wake-1)//rate;count=len(script['frames']);loop=script['loop_start']
        if cursor>=count:cursor=loop+(cursor-loop)%(count-loop)
        step=(wake-1)%rate==0 and cursor in script['footsteps']
        rows.append((image(script,wake,rate),FOOTSTEP_BASE if step else 0))
    return rows
