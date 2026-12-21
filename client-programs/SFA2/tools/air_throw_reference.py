"""Recovered original air-throw phase machine, in original 8.8 coordinates.

This model is checked against executed original handlers before its AVR port.
Animation nodes and attachments come from original WRAM, not fitted motion.
"""
import struct

def signed(value):return value-256 if value&128 else value
def word(raw,at):return int.from_bytes(raw[at:at+2],'little')
def wrap(value):return (value+32768)%65536-32768

class AirThrow:
    def __init__(self,name,record,actor):
        self.name=name;self.record=record;self.active=True
        self.phase=actor[7];self.timer=actor[44]
        self.pc=word(actor,26);self.wait=actor[30];self.flags=actor[31]
        self.x=int.from_bytes(actor[8:11],'little');self.y=int.from_bytes(actor[11:14],'little')
        self.ground=word(actor,76);self.face=actor[19]&64
        self.vx,self.vy,self.ax,self.ay=struct.unpack_from('<hhhh',actor,50)
        self.held=True;self.damaged=False;self.release=False

    @property
    def node(self):return self.record['nodes'][str(self.pc)]

    def begin(self,phase):
        self.pc=self.record['roots'][str(phase)]
        self.wait=self.node['duration'];self.flags=self.node['flags']

    def animate(self):
        self.wait=(self.wait-1)&255
        if not self.wait:
            self.pc=self.node['next'];self.wait=self.node['duration'];self.flags=self.node['flags']

    def integrate(self):
        self.x=(self.x+self.vx)&0xffffff
        if self.vy>0:self.y=(self.y&0xff0000)|max(0,(self.y&65535)-self.vy)
        else:self.y=(self.y-self.vy)&0xffffff
        self.vx=wrap(self.vx+self.ax);self.vy=wrap(self.vy+self.ay)

    def floor(self,clear_fraction=False):
        self.y=(self.ground<<8)|(0 if clear_fraction else self.y&255)

    def release_victim(self):self.held=False;self.release=True

    def step(self):
        name=self.name;self.release=False
        if name=='ken':
            if self.phase==2:
                self.timer-=1
                if not self.timer:self.phase=4
            elif self.phase==4:
                self.ax=0;self.integrate()
                if self.y>>8>=self.ground:
                    self.floor();self.phase=6;self.vx=-1024 if self.face else 1024;self.ax=self.vy=self.ay=0
            elif self.phase==6:
                self.integrate()
                if self.flags&127:self.phase=8;self.damaged=True;self.release_victim()
            elif self.flags&128:
                self.active=False;self.face^=64;self.floor(True);return
            self.animate()
        elif name=='charlie':
            if self.phase==2:
                self.timer-=1
                if not self.timer:self.phase=4
            if self.phase==4:
                self.integrate()
                if self.y>>8>=self.ground:
                    self.phase=6;self.floor(True);self.damaged=True;self.begin(6);return
            elif self.phase==6:
                if self.flags:self.phase=8;self.release_victim()
            elif self.phase==8 and self.flags&128:self.active=False;return
            self.animate()
        elif name=='guy':
            if self.phase==2:
                self.timer-=1
                if not self.timer:self.phase=4
                return
            if self.phase==4:
                self.integrate()
                if self.vy<0 and self.y>>8>self.ground:
                    self.phase=6;self.floor(True);self.damaged=True;self.begin(6);return
            elif self.phase==6:
                if self.flags:
                    self.phase=8;self.release_victim();self.vy=1024
                    self.integrate()
            elif self.phase==8:
                self.integrate()
                if self.vy<0 and self.y>>8>self.ground:self.floor(True);self.active=False;return
            self.animate()
        elif name=='chun-li':
            if self.phase==2:
                self.timer-=1
                if not self.timer:self.phase=4
                return
            if self.phase==4:
                self.integrate()
                if self.vy<0 and self.y>>8>self.ground:
                    self.phase=8;self.floor(True);self.begin(8);return
                if self.flags&127:self.phase=6;self.damaged=True;self.release_victim()
            elif self.phase==6:
                self.integrate()
                if self.vy<0 and self.y>>8>self.ground:self.floor(True);self.active=False;return
            elif self.phase==8:
                self.phase=10;self.damaged=True;self.release_victim()
            elif self.phase==10 and self.flags&128:self.active=False;return
            self.animate()
        else:
            assert name=='m-bison'
            if self.phase==2:
                if self.flags!=2:self.integrate()
                if self.flags==1:
                    self.phase=4;self.damaged=True;self.release_victim()
                    self.vy=0;self.vx=-170 if self.face else 170;self.ax=3 if self.face else -3
            else:
                self.integrate()
                if self.y>>8>=self.ground:self.floor(True);self.active=False;return
            self.animate()

    def attach(self,victim_identity,camera,actor_half,victim_half):
        dx,dy,flags,entry=self.node['attachments'][victim_identity]
        dx=signed(dx);dy=signed(dy)
        if self.face:dx=-dx
        ax=self.x>>8;bx=ax+dx;by=(self.y>>8)-dy
        left=(ax,actor_half) if ax<bx else (bx,victim_half)
        lo=left[0]-left[1]-camera-(left[0]<left[1])
        right=(bx,victim_half) if ax<bx else (ax,actor_half)
        hi=right[0]+right[1]-camera-256-(right[0]+right[1]<camera)
        shift=-lo if lo<=0 else -hi if hi>=0 else 0
        if shift:self.x=(self.x+(shift<<8))&0xffffff;bx+=shift
        return bx,by,self.face^(flags&240),entry//4
