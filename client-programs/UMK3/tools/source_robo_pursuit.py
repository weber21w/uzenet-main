"""Cyrax's pursuit loop: independent integer-root steering oracle.

The target's full root and airborne state are supplied per process visit,
so tests can exercise either actor order without hiding its own physics.
"""
import struct
from source_combat import check_executable
from source_object_flags import function

GRAVITY=0x6ccc


def verify(exe):
    base=check_executable(exe)
    checks={0x80096e4c+9*4:0x80065a14,
        0x80065a5c:0x34040003,0x80065a64:0x34040004,
        0x80065a78:0x34130006,0x80065a8c:0x34020003}
    for address,expected in checks.items():
        actual=struct.unpack_from('<I',exe,address-base+2048)[0]
        assert actual==expected,(hex(address),hex(actual),hex(expected))
    text=function('MKPROP.C','prop_do_robo_air_grab')
    for statement in ('process_sleep(3);','init_anirate(4);','loop=6;',
                      'current_proc->p_comp_flag=PC_ROBO_AIR;',
                      'xval=(xval/hypo)*12;','yval=(yval/hypo)*12;',
                      'if (get_x_dist>SCX(0x45))','while(--loop>0);',
                      'flight(obj,DONT_TOUCH,DONT_TOUCH,SCY(0x8000),NEVER_ANI,-1);'):
        assert statement in text,statement
    assert text.index('process_sleep(1);')<text.index('next_anirate();')<text.index('xval=(xval/hypo)*12;')
    return dict(source='MKPROP prop_do_robo_air_grab; MOVES robo2_lp_close/robo2_block_close; MKANI init_anirate/next_anirate',
        instructions={hex(a):hex(w) for a,w in checks.items()},initial_sleep=3,
        first_steering_wake=4,animation_rate=4,close_ticks=6,close_distance=55,
        normalization='signed truncate(d/hypotenuse)*12, integer object roots',
        zero_length_extension='stationary vector; consume a close tick safely')


def divide(n,d):
    return -(abs(n)//d) if n<0 else n//d


def steering(owner,target):
    dx=(target[0]//65536-owner[0]//65536)*65536
    dy=(target[1]//65536-owner[1]//65536)*65536
    a,b=sorted((abs(dx),abs(dy)))
    length=max(1,(b+a//2)//65536)
    return divide(dx,length)*12,divide(dy,length)*12


class Pursuit:
    def __init__(self,x,y):
        self.x,self.y=x,y;self.vx=self.vy=0
        self.age=0;self.close=6;self.cancel=None;self.landing=None

    def visit(self,target,airborne):
        age=self.age
        if self.cancel is None and age>=4:
            self.vx,self.vy=steering((self.x,self.y),target)
            if airborne and abs(target[0]//65536-self.x//65536)<=55:self.close-=1
            if not airborne or not self.close:
                self.cancel=age;self.y=min(self.y//65536,0)*65536+(self.y&65535)
        if self.cancel is not None and age>self.cancel and self.y//65536>=0:
            self.landing=age;self.y&=65535;self.vx=self.vy=0
        pose=3 if self.cancel is not None else min(age//4,2)
        pre=(self.x,self.y)
        if self.landing is None:
            if self.cancel is not None:self.vy+=GRAVITY
            self.x+=self.vx;self.y+=self.vy
        self.age+=1
        return dict(age=age,pre=pre,post=(self.x,self.y),vx=self.vx,vy=self.vy,
            picture_index=pose,lp_enabled=age>=3 and self.cancel is None,
            cancel=self.cancel,landing=self.landing)
