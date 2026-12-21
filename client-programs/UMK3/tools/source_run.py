"""Native ANIM_RUN commands; retain its warmup, loop entry and footstep calls."""
RUN_RATES=(3,3,3,4,3,6,3,6)  # MKJOY run_setup: Kano/Sub-Zero/Sonya/Liu/Sektor/Cyrax/Stryker/Smoke.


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
