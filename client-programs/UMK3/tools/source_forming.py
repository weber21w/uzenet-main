"""MKANI actor/slave script visits during the supported MKZAP windups.

Frames refer to separate native objects. Only the actor channel controls a
sleep, except ANI_SLANI_SLEEP; END itself does not add a video field.
"""
from source_combat import part_start

class Cursor:
    def __init__(self,fighter,animation,part=0):
        self.fighter=fighter;self.pos=part_start(fighter,animation,part)
        self.actor=self.slave=None
    def next(self,channel='actor'):
        match=False;callbacks=[];created=False;self.created_pose=None
        for _ in range(64):
            code=self.fighter.u32(self.pos);self.pos+=4
            if code==0:return False,match,created,callbacks
            if code==1:self.pos=self.fighter.u32(self.pos)
            elif code==6:
                callback=self.fighter.u32(self.pos);self.pos+=4
                assert callback in (5,7,9,10),callback
                callbacks.append(callback)
            elif code==11:
                self.slave=self.fighter.u32(self.pos);self.pos+=4
                self.created_pose=self.slave
                assert self.slave>15;match=created=True
            elif code in (12,14):
                assert self.slave is not None
                self.slave=self.fighter.u32(self.pos);self.pos+=4
                assert self.slave>15;match=True
                if code==14:return True,match,created,callbacks
            elif code>15:
                setattr(self,channel,code)
                return True,match,created,callbacks
            else:raise AssertionError(('Unsupported forming command',code))
        raise AssertionError('Unterminated forming visit')

def program(fighter,kind):
    """One source-visible slave picture per field; no free-flight pictures."""
    result=[];matches=[];creates=[];events=[]
    def sleep(cursor,rate):
        alive,match,created,callbacks=cursor.next()
        if match:matches.append(len(result))
        if created:creates.append(len(result))
        events.append(dict(field=len(result),awake=alive,match=match,created=created,created_pose=cursor.created_pose,callbacks=callbacks,position=cursor.pos))
        if alive:result.extend([cursor.slave]*rate)
        return alive
    if kind=='knife':
        actor=Cursor(fighter,36);knife=Cursor(fighter,55)
        assert actor.next()[0];result=[None]*3
        # setup_proj_obj creates and matches once, then double_next_a9
        # advances both cursors without any further root matching.
        matches.append(3);creates.append(3)
        while True:
            actor.next()
            alive,*_=knife.next(channel='slave')
            if not alive:break
            result.extend([knife.slave]*3)
    elif kind=='ice':
        cursor=Cursor(fighter,36)
        while sleep(cursor,3):pass
        assert len(result)==9 and cursor.slave is not None
        # ice_collision_check advances the slave before each of five sleeps.
        for _ in range(5):
            alive,*_=cursor.next(channel='slave');assert alive
            result.extend([cursor.slave]*3)
    else:
        animation,rate={'rings':(36,3),'high':(36,4),'low':(65,4),'air':(66,2),'sky':(65,3)}[kind]
        cursor=Cursor(fighter,animation)
        while sleep(cursor,rate):pass
        if kind in ('high','low','air'):
            # Initial precheck at the END wake; a miss advances the slave
            # immediately and sleeps four, including low/air's first image.
            while sleep(cursor,4):pass
        elif kind=='sky':
            while sleep(cursor,2):pass
            release=len(result)
            while sleep(cursor,3):pass
            assert release==21 and len(result)==39
    expected={'knife':21,'ice':24,'rings':15,'high':28,'low':24,'air':20,'sky':39}[kind]
    assert len(result)==expected,(kind,len(result))
    return dict(kind=kind,poses=result,match_fields=sorted(set(matches)),create_fields=sorted(set(creates)),events=events,
        release=21 if kind=='sky' else len(result),delete=len(result))
