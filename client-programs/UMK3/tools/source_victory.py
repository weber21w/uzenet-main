"""MKCANNED.C victory_animation sleeps with the supplied fighter scripts."""


def recipe(fighter,slot):
    frames=fighter.animation(13)
    ticks=[4 if slot==1 else 5]*len(frames)
    if slot==3:
        # mframew(5), sleep(12), then mframew(4) after the script's zero.
        ticks[-1]+=12
        tail=fighter.animation(13,part=1)
        frames+=tail;ticks += [4]*len(tail)
    return frames,ticks
