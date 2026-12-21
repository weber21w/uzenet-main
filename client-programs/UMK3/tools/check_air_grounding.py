"""UMK3 air_combo_setup followed by close-attack init_special on the AVR.

Actual air contacts establish the pause. Matched X/Y fractions survive, but
do_elbow/do_knee must restore the owner's integer floor before collision/draw.
Separate field-four probes test the original is_he_airborn Y-or-velocity gate.
"""
import json,struct
from pathlib import Path
import numpy as np
from PIL import Image
from native_fixture import Scene

OUT=Path(__file__).resolve().parents[1]/'build/actors'
FIGHTERS=(1,2,3,5)


class CapScene(Scene):
    def __init__(self,api,symbols,reset):
        super().__init__(api,symbols);self.reset=reset
        self.combat=json.loads((OUT/'combat.json').read_text())['fighters']
        self.graphics=json.loads((OUT/'psx.json').read_text())['fighters']
        self.grounds=[r['ground'] for r in json.loads((OUT/'reactions.json').read_text())['fighters']]
        self.data=(OUT/'MK.DAT').read_bytes()
    def val(self,n,p=0):return self.raw(n,2)[p]
    def word(self,n,p=0):return struct.unpack('<HH',self.raw(n,4))[p]
    def pair(self,n,p,v):b=list(self.raw(n,2));b[p]=v&255;self.write(n,b)
    def words(self,n,p,v):b=list(struct.unpack('<HH',self.raw(n,4)));b[p]=v&65535;self.write(n,struct.pack('<HH',*b))
    def run(self,n):self.api.command('STEP_INTO');self.api.command(f'RUN_TO {self.symbols[n]//2}');self.api.wait()
    def field(self,keys=(0,0),stop='mk_simulated'):
        self.run('mk_input_ready');self.write('mk_input_raw',struct.pack('<HH',*keys));self.run(stop)
    def begin(self,f,other,p,mirror=False,blocked=False,kind=0):
        self.reset(f,mirror);t=1-p
        for n in ('mk_fighter','mk_roster','oldfighter'):self.pair(n,t,other)
        base=self.camera()>>16;points=[0,0];points[p]=((base+(220 if mirror else 100))<<16)+5001;points[t]=points[p]+(-50 if mirror else 50)*65536+8122
        self.place_roots(points);self.face_players();self.write('mk_no_repell',[255]);self.write('mk_dispatch_first',[p])
        self.pair('mk_action',p,8+(kind&1));self.pair('mk_action_tick',p,7);self.pair('mk_stance',p,4)
        self.pair('mk_launch_height',p,8);self.pair('jump_dx',p,(-24 if mirror else 24) if kind>=2 else 0)
        self.words('mk_jump_fraction',p,61999);self.words('mk_jump_fraction',t,54321)
        keys=[0,0];keys[t]=2048 if blocked else 0;self.field(keys)
        assert self.val('mk_skill_step',p)==1 and self.val('mk_action_tick',p)==1,(f,other,p,mirror,blocked,kind,'native initial air contact failed')
        assert self.word('mk_hits',p)==int(not blocked) and self.word('mk_blocks',t)==int(blocked)
        return keys
    def at(self,p,age,keys):
        while self.val('mk_action_tick',p)<age:self.field(keys)
        assert self.val('mk_action_tick',p)==age and self.val('mk_action',p) in (8,9)
    def probe(self,t):
        self.pair('mk_projectile',t,self.val('mk_fighter',t)+1);self.pair('mk_projectile_age',t,10)
        self.words('mk_projectile_x',t,(self.camera()>>16)+160);self.words('mk_projectile_y',t,-1000)
    @staticmethod
    def unpack(b,w,h):
        a=np.frombuffer(b,np.uint8).reshape(h,w//2)
        return np.stack((a>>4,a&15),axis=-1).reshape(h,w)
    def pixels(self,p,slot,label):
        # Clear combat effects at the ordinary post-simulation boundary.
        # Draw each retained history bank before comparing the full playfield.
        for bank in range(2):
            drawn=self.capture(lambda:(self.write('mk_projectile',[0,0]),self.write('mk_blood_age',[0,0])))
            # Combo debug picture is an animation age, not a bitmap ID.
            # The persistent process-picture snapshot retains the real ID.
            frame=drawn.word('mk_dispatch_pose',p)
            offset,w,left,h,top=struct.unpack_from('<IBbBb',self.data,self.graphics[slot]['directory']+frame*8)
            assert self.val('mk_draw_air',p)==0 and self.val('draw_y',p)==38+top,(label,bank,'cap picture was shifted away from its own floor',frame,top,self.val('mk_draw_air',p),self.val('draw_y',p),list(self.raw('mk_action',2)),list(self.raw('mk_prop_y',4)),list(self.raw('mk_air_chain',2)),list(self.raw('mk_psx_animation',2)))
            assert struct.unpack('<II',self.raw('draw_address',8))[p]==offset,'rendered cap bitmap address differs from its native process picture'
            expected=self.background().copy();xs=struct.unpack('<hh',self.raw('draw_x',4));ys=self.raw('draw_y',2);ws=self.raw('draw_width',2);hs=self.raw('draw_height',2);addresses=struct.unpack('<II',self.raw('draw_address',8))
            for q in self.draw_order():
                im=self.unpack(self.data[addresses[q]:addresses[q]+ws[q]*hs[q]//2],ws[q],hs[q])
                if self.val('flip',q):im=im[:,::-1]
                for y in range(hs[q]):
                    yy=ys[q]+y;lo=max(0,xs[q]);hi=min(160,xs[q]+ws[q])
                    if 15<=yy<126 and hi>lo:
                        src=im[y,lo-xs[q]:hi-xs[q]];dst=expected[yy,lo:hi];dst[src!=0]=src[src!=0]
            actual=self.unpack(self.api.memory('SPIRAM',self.val('walk_front')*65536,10240),160,128)
            assert np.array_equal(actual[15:126],expected[15:126]),(label,bank,'cap/target/background pixels or history erase')
        palette=np.frombuffer(self.raw('walk_palette',16),np.uint8).astype(int);rgb=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1).astype(np.uint8)
        Image.fromarray(rgb[actual]).resize((640,512),Image.Resampling.NEAREST).save(OUT/(label+'.png'))


def exercise(api,symbols,reset):
    s=CapScene(api,symbols,reset);cases=[];guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for a,f in enumerate(FIGHTERS):
        for v,other in enumerate(FIGHTERS):
            for p in (0,1):
                for selector,key in enumerate((2,512)):
                    t=1-p;mirror=bool((a+v+p+selector)&1);blocked=bool((a+2*v+p+selector)&1)
                    keys=s.begin(f,other,p,mirror,blocked,(a+v+p)%3);s.at(p,5,keys)
                    fraction=(0,65535,12345,54321)[(a+v+p+selector)%4];s.words('mk_jump_fraction',t,fraction)
                    s.probe(t);keys[p]=key;s.field(keys)
                    assert s.val('mk_air_chain',p) and s.val('mk_strike_kind',p)==8+selector and s.val('mk_action_tick',p)==1,'first native close-attack field'
                    assert struct.unpack('<hh',s.raw('mk_prop_y',4))[p]==0,(f,other,p,selector,'init_special must re-ground integer Y after matched roots')
                    assert s.word('mk_jump_fraction',p)==fraction,'grounding must retain matched target Y fraction'
                    assert struct.unpack('<4h',s.raw('mk_collision_root',8))[p*2+1]==-s.grounds[a],'actual cap hurt-root lookup must use own floor'
                    face=s.val('attack_facing',p);dx=s.combat[a]['normals'][8+selector]['streams'][0][0][1]
                    applied=struct.unpack('<ii',s.raw('native_applied',8));expected=(408-dx if face else -408+dx)*8192+applied[p]-applied[t]
                    assert s.q16(p)-s.q16(t)==expected,'grounding changed matched native X/fraction or first close root step'
                    assert s.val('mk_no_block',t)==int(not blocked),'air-cap victim no-block flag'
                    cases.append(dict(test='matched full X/Y fractions then own integer floor and real hurt lookup',fighter=f,opponent=other,player=p,mirror=mirror,blocked=blocked,selector=selector,y_fraction=fraction))
                    if p==0 and v==(a+1)%4:
                        s.pixels(p,a,f'air-cap-ground-{f}-{selector}')
                        cases.append(dict(test='both framebuffer histories render grounded cross-character cap',fighter=f,opponent=other,selector=selector))
        print(f'Native cap grounding/fractions/hurt/pixels passed: {f}',flush=True)
    # The shared cache is not a reason to read inactive combo graphs every
    # ordinary field. Verify actual linked AVR function entries, not a timer.
    reset(1);api.command('PROFILE CLEAR');api.command('PROFILE ON')
    for _ in range(16):s.field()
    api.command('PROFILE OFF');r=api.command(f'READ_PROFILE {symbols["PsxComboAt"]//2} 1')['samples'][0]
    assert r['hits']==0,'idle actors still perform unconditional combo-rule SPI reads'
    cases.append(dict(test='inactive combo finish avoids graph SPI reads',fields=16,combo_rule_entries=r['hits'],saved_calls=32,saved_spi_bytes=736))
    assert s.raw('__bss_end',16)==bytes([165])*16,'cap grounding stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)


def exercise_eligibility(api,symbols,reset):
    s=CapScene(api,symbols,reset);cases=[];names=('ground','jump-floor','controlled-moving-floor','controlled-stopped-floor','reaction-moving-floor','reaction-landed-floor','released-throw-floor','held-throw-floor','fraction-only','controlled-above')
    expected=(True,False,False,True,False,True,False,True,True,False)
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for a,f in enumerate(FIGHTERS):
        for p in (0,1):
            for first in (p,1-p):
                for kind,name in enumerate(names):
                    t=1-p;keys=s.begin(f,FIGHTERS[(a+1)%4],p,bool((a+p+kind)&1));s.at(p,4,keys);s.write('mk_dispatch_first',[first])
                    s.field(keys,stop='PsxAirComboInput')
                    assert s.val('mk_action_tick',p)==4
                    # Transient object-state probes stop after the real gate,
                    # then restore the target before its ordinary visit runs.
                    fields={'mk_action':2,'mk_native_jump':2,'mk_native_y':2,'mk_stance':2,'mk_movement_step':2,'mk_jump_fields':2,'mk_prop_y':4,'mk_jump_height':2,'mk_launch_height':2,'mk_reaction':2,'mk_react_age':2,'mk_jump_fraction':4,'prop_frame':32,'react_rule':16,'mk_throw_owner':1,'throw_edge':1,'mk_throw_victim_tick':1,'throw_rule':15}
                    saved={n:s.raw(n,c) for n,c in fields.items()}
                    for n in ('mk_action','mk_native_jump','mk_stance','mk_jump_height','mk_launch_height','mk_reaction'):s.pair(n,t,0)
                    s.words('mk_prop_y',t,0);s.words('mk_jump_fraction',t,65535 if kind==8 else 12345);s.write('mk_throw_owner',[0])
                    if kind==1:s.pair('mk_native_jump',t,1);s.pair('mk_stance',t,4);s.pair('mk_movement_step',t,10);s.pair('mk_jump_fields',t,40)
                    elif kind in (2,3,9):
                        s.pair('mk_action',t,12);b=bytearray(s.raw('prop_frame',32));struct.pack_into('<H',b,t*16+14,0x8000 if kind==2 else 0);s.write('prop_frame',b)
                        if kind==9:s.words('mk_prop_y',t,-1)
                    elif kind in (4,5):
                        s.pair('mk_action',t,4);s.pair('mk_reaction',t,14);s.pair('mk_react_age',t,0 if kind==4 else 128)
                        b=bytearray(s.raw('react_rule',16));b[t*8+5]=128;s.write('react_rule',b)
                    elif kind in (6,7):
                        s.pair('mk_action',t,17);s.write('mk_throw_owner',[p+1]);s.write('throw_edge',[8 if kind==6 else 0]);s.write('mk_throw_victim_tick',[19]);b=bytearray(s.raw('throw_rule',15));b[9]=20;s.write('throw_rule',b)
                    s.run('mk_air_ground_checked');accepted=bool(s.val('mk_skill_tick',p)&2)
                    assert accepted==expected[kind],(f,p,first,name,'is_he_airborn gate must use integer Y OR vertical velocity',accepted)
                    for n,b in saved.items():s.write(n,b)
                    s.run('mk_simulated')
                    cases.append(dict(test='native field-four Y/velocity eligibility',fighter=f,player=p,first=first,state=name,eligible=accepted))
        print(f'Native air-cap eligibility Y/velocity probes passed: {f}',flush=True)
    assert s.raw('__bss_end',16)==bytes([165])*16,'cap eligibility stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
