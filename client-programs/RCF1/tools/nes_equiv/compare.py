#!/usr/bin/env python3
"""Pass223 equivalence test: run the ORIGINAL R.C. Pro-Am 6502 routines
(from the byte-exact Rev-A ROM rebuilt from disasm/traditional) in a small
6502 interpreter, and the C port (car_physics.c, host build) on the same
inputs, and compare every state byte every frame.

  make -C tools/nes_equiv        # builds host_phys and rcproam.nes (cc65)
  python3 tools/nes_equiv/compare.py [rom.nes]
"""
import sys, random, subprocess
import os
HERE=os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,HERE)
from cpu6502 import CPU
rom=open(sys.argv[1] if len(sys.argv)>1 else os.path.join(HERE,'rcproam.nes'),'rb').read()
prg=rom[16:16+32768]
def fresh():
    m=bytearray(65536); m[0x8000:0x10000]=prg
    for a in (0xC4B9,0xC4C6): m[a]=0x60     # sound queue -> RTS
    return m
# RAM addresses (slot 0)
XF,YF,XL,XH,YL,YH=0x05BC,0x05C4,0x049C,0x04EC,0x04C4,0x0514
HEAD,DHEAD,SPF,SPI,SLF,SLIP,KICK,RMAG,RANG=0x05CC,0x05D4,0x05D8,0x05DC,0x05E4,0x05E8,0x05F4,0x05EC,0x05F0
CLS,TIRE,ACC,ENG,STATE,TGT=0x03F9,0x0453,0x0454,0x0455,0x0474,0x0604
def nes_frame(cpu,inp,fr):
    m=cpu.m
    held=(1 if inp&2 else 0)|(2 if inp&1 else 0)|(0x40 if inp&4 else 0)   # R=bit0 L=bit1 B=0x40
    m[0x27]=held; m[0x09]=fr&0xFF; m[0x00]=0x90
    cpu.call(0x9E52)
    cpu.x=0
    for r in (0xB81C,0xB8ED):
        cpu.x=0; cpu.call(r)
    m[DHEAD]=m[HEAD]
    for r in (0xB6FE,0xB948,0xB92A,0xB7A0):
        cpu.x=0; cpu.call(r)
def nes_state(m):
    s8=lambda v: v-256 if v>127 else v
    return (m[XL]|m[XH]<<8,m[XF],m[YL]|m[YH]<<8,m[YF],m[HEAD],m[SPI],m[SPF],m[SLF],s8(m[SLIP]),s8(m[KICK]),m[RMAG],m[RANG],m[TGT])
def run(seed,frames,setup):
    rnd=random.Random(seed)
    m=fresh(); cpu=CPU(m)
    m[CLS],m[TIRE],m[ACC],m[ENG]=setup; m[STATE]=5
    m[XL],m[XH],m[YL],m[YH]=0,2,0,2; m[XF]=m[YF]=0x80
    m[0x72]=0
    cmds=[f"{setup[0]} {setup[1]} {setup[2]} {setup[3]}", "I 512 128 512 128 0 0 0 0 0 0 0 0"]
    inputs=[]; inp=4
    for fr in range(frames):
        if rnd.random()<0.08:
            inp=rnd.choice([4,4,4,5,6,0,1,2,5,6,4])
        inputs.append(inp)
    # occasional recoil injections to exercise B92A
    inj={}
    for fr in range(50,frames,397):
        inj[fr]=(rnd.randrange(0,0x70)&0xF0|8, rnd.randrange(256))
    for fr,inp in enumerate(inputs):
        if fr in inj:
            cmds.append("J %d %d"%inj[fr])
        cmds.append(f"F {inp} {fr&255}")
    out=subprocess.run([os.path.join(HERE,'host_phys')],input='\n'.join(cmds)+'\n',capture_output=True,text=True).stdout.split('\n')
    k=0; bad=0
    m=fresh(); cpu=CPU(m)
    m[CLS],m[TIRE],m[ACC],m[ENG]=setup; m[STATE]=5
    m[XL],m[XH],m[YL],m[YH]=0,2,0,2; m[XF]=m[YF]=0x80; m[0x72]=0
    maxslip=0; maxspd=0
    for fr,inp in enumerate(inputs):
        if fr in inj: m[RMAG],m[RANG]=inj[fr]
        nes_frame(cpu,inp,fr)
        ns=nes_state(m)
        cs=tuple(int(v) for v in out[fr].split())
        maxslip=max(maxslip,abs(ns[8])); maxspd=max(maxspd,ns[5])
        if ns!=cs:
            bad+=1
            if bad<=3: print('  MISMATCH fr',fr,'inp',inp,'\n   nes',ns,'\n   c  ',cs)
    return bad,maxslip,maxspd
tot=0
for seed in range(6):
    setup=[(0,0,0,0),(1,2,2,2),(2,4,4,4),(0,1,3,1),(2,0,1,3),(1,4,0,0)][seed]
    bad,ms,mx=run(seed,1500,setup)
    print('seed',seed,'setup',setup,'frames 1500 mismatches',bad,'max|slip|',ms,'max speed',mx)
    tot+=bad
print('TOTAL mismatches',tot)

# ---- impact response equivalence ----
rnd=random.Random(99); cmds=["0 0 0 0"]; cases=[]
for i in range(3000):
    st=(rnd.randrange(256),rnd.randrange(0x70),rnd.randrange(256),rnd.randrange(256),rnd.randrange(-40,40),rnd.randrange(-8,8))
    ang=rnd.choice([0x40,0x80,rnd.randrange(256)]); side=rnd.choice([0,0xFF])
    cases.append((st,ang,side))
    h,sp,spf,slf,sl,k=st
    cmds.append(f"I 512 77 512 99 {h} {sp} {spf} {slf} {sl} {k} 0 0")
    cmds.append(f"R {ang} {side}")
out=subprocess.run([os.path.join(HERE,'host_phys')],input='\n'.join(cmds)+'\n',capture_output=True,text=True).stdout.split('\n')
bad=0; hard=0
for i,(st,ang,side) in enumerate(cases):
    m=fresh(); cpu=CPU(m); h,sp,spf,slf,sl,k=st
    m[STATE]=5; m[0x05B8]=0; m[0x51]=0; m[0x040A]=side; m[0x0564]=0
    m[XL],m[XH],m[YL],m[YH]=0,2,0,2; m[XF]=77; m[YF]=99
    m[HEAD],m[SPI],m[SPF],m[SLF],m[SLIP],m[KICK]=h,sp,spf,slf,sl&0xFF,k&0xFF
    m[RMAG]=m[RANG]=0
    cpu.x=0; cpu.a=ang; cpu.call(0xA247)
    ns=nes_state(m); cs=tuple(int(v) for v in out[i].split())
    if ns[10]: hard+=1
    if ns[:12]!=cs[:12]:
        bad+=1
        if bad<=3: print('IMPACT MISMATCH',st,hex(ang),side,'\n nes',ns,'\n c  ',cs)
print('impact cases',len(cases),'hard impacts',hard,'mismatches',bad)
