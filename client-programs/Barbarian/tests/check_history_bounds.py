"""Run linked old-pose bound commits and repairs against independent row pixels."""
from pathlib import Path
import hashlib,json,random,re
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1];O=R/'default'
avr.artifact=lambda profile,suffix:O/('Barbarian'+suffix)
def table(file,name):
    text=re.sub(r'/\*.*?\*/','',file.read_text(),flags=re.S)
    return list(map(int,re.findall(r'\d+',re.search(r'\b'+name+r'\[[^;]*?=\s*\{(.*?)\};',text,re.S)[1])))
offsets=table(R/'data/sprite-spanfmt.inc','barbSpriteOffsets')
sizes=[v&511 for v in table(R/'data/sprite-spanfmt.inc','barbSpriteBytes')]
widths=table(R/'data/sprite-ids.inc','sprite_widths');heights=table(R/'data/sprite-ids.inc','sprite_heights')
yb=table(R/'data/sprite-spanfmt.inc','barbSpriteYBounds')
poses=(R/'data/BARB-SPR.DAT').read_bytes();headers=[];packed=[]
assert max(widths)<=60 and max(heights)<=80
for f,size in enumerate(sizes):
    pos=offsets[f];rows=[];bounds=bytearray([255])*80
    for y in range(heights[f]):
        l,r=poses[pos:pos+2];pos+=2;rows.append((l,r,pos-offsets[f]))
        if l!=255:
            bounds[y]=(min(l//2,15)<<4)|min((widths[f]-r)//2,15);pos+=(r-l+3)//4
            assert bounds[y]!=255
            assert (bounds[y]>>4)*2<=l<r<=widths[f]-(bounds[y]&15)*2
    headers.append(rows);packed.append(bounds)
class Bounds(avr.AVR):
    def before_step(self):
        assert self.code[self.pc][1] not in ('cli','sei','in','out')
        return False
cpu=Bounds('three');s=avr.symbols('three');cpu.flash[:61440]=(O/'BARBARIN.UZE').read_bytes()[512:61952]
rng=random.Random(0x424e4453);commit_cases=rows=groups=total_damage=canvas_damage=0
def abi_run(name,registers):
    cpu.r[:]=registers;cpu.calls=[];cpu.stack=[];cpu.cycles=0;saved=cpu.r[:]
    cpu.run(s[name],-1)
    assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0
    assert not cpu.calls and not cpu.stack
for case in range(76*2*5):
    cpu.mem[:]=bytes([165])*65536
    current=case%5;buffer=case//5%2
    cpu.mem[s['nextSprite']]=current
    expected=bytearray(cpu.mem)
    expected[s['barbAsmBoundsValid']+buffer]=min(current,2) if current<2 else 3
    for i in range(min(current,2)):
        f=(case//10+i*17)%76;cache=s['workBuf'] if i==0 else s['barbAsmPoseB']
        cpu.mem[s['spr']+i*6+4]=f;expected[s['spr']+i*6+4]=f
        cpu.mem[cache:cache+sizes[f]]=poses[offsets[f]:offsets[f]+sizes[f]]
        expected[cache:cache+sizes[f]]=poses[offsets[f]:offsets[f]+sizes[f]]
        at=s['barbAsmRowBounds']+buffer*160+i*80;expected[at:at+80]=packed[f]
    regs=[rng.randrange(256) for _ in range(32)];regs[1]=0;regs[24]=buffer
    abi_run('BarbRememberBounds',regs)
    assert cpu.mem==expected,('Commit memory',case,[(hex(i),a,b) for i,(a,b) in enumerate(zip(cpu.mem,expected)) if a!=b][:8])
    commit_cases+=1
for f in range(76):
    for facing in (0,128):
        for buffer in (0,1):
            cpu.mem[:]=bytes(65536)
            current=0 if f%7==0 else 1
            cpu.mem[s['nextSprite']]=current;cpu.mem[s['barbAsmCount']+buffer]=1
            cpu.mem[s['barbAsmBoundsValid']+buffer]=1
            at=s['barbAsmOldBounds'];cpu.mem[at:at+4]=(s['barbAsmRowBounds']+buffer*160).to_bytes(2,'little')+bytes(2)
            at=s['barbAsmRowBounds']+buffer*160;cpu.mem[at:at+80]=packed[f]
            flags=facing|(2 if f%3==0 else 0)
            x=(-25,32,173,207)[f%4];ay=(-32,20,75)[f%3]
            old=x.to_bytes(2,'little',signed=True)+ay.to_bytes(2,'little',signed=True)+bytes([f,flags])
            at=s['barbAsmHistory']+buffer*24;cpu.mem[at:at+6]=old
            nf=(f+13)%76;nx=x+9;ny=ay+(-8,6,21)[f%3];nflags=facing^128
            cpu.mem[s['spr']:s['spr']+6]=nx.to_bytes(2,'little',signed=True)+ny.to_bytes(2,'little',signed=True)+bytes([nf,nflags])
            cpu.mem[s['workBuf']:s['workBuf']+sizes[nf]]=poses[offsets[nf]:offsets[nf]+sizes[nf]]
            cpu.mem[0x3140]=3;groups+=1
            for y in range(128):
                left,right=107,0;oldleft,oldright=107,0
                sy=y-ay;top,bottom=yb[f*2:f*2+2]
                # Wound overlays have their own damage span. Old actor canvas
                # repair, including the baseline, uses the actual pose Y range.
                if top<=sy<bottom:
                    lo,hi=x,x+widths[f]
                    if not (flags&2 and 32<=sy<60):
                        b=packed[f][sy] if 0<=sy<80 else 255
                        if b!=255:
                            l=(b>>4)*2;r=widths[f]-(b&15)*2
                            lo,hi=(x+widths[f]-r,x+widths[f]-l) if flags&128 else (x+l,x+r)
                        else:lo=hi=0
                    lo=max(lo,0);hi=min(hi,214)
                    if lo<hi:left,right=lo//2,(hi+1)//2
                    lo=max(x,0);hi=min(x+widths[f],214)
                    if lo<hi:oldleft,oldright=lo//2,(hi+1)//2
                ns=y-ny
                if current and 0<=ns<heights[nf]:
                    l,r,_=headers[nf][ns]
                    if l!=255:
                        lo,hi=(nx+widths[nf]-r,nx+widths[nf]-l) if nflags&128 else (nx+l,nx+r)
                        lo=max(lo,0);hi=min(hi,214)
                        if lo<hi:
                            left,right=min(left,lo//2),max(right,(hi+1)//2)
                            oldleft,oldright=min(oldleft,lo//2),max(oldright,(hi+1)//2)
                regs=[rng.randrange(256) for _ in range(32)];regs[1]=0
                for reg,value in ((22,0x3000),(20,0x3100),(18,0x3110),(16,0x3120),(14,0x3140)):
                    regs[reg]=value&255;regs[reg+1]=value>>8
                regs[24]=y;regs[12]=1;regs[10]=buffer
                abi_run('BarbPrepareRows',regs)
                assert (cpu.mem[0x3100],cpu.mem[0x3110])==(left,right),('Repair',f,flags,buffer,y,(cpu.mem[0x3100],cpu.mem[0x3110]),(left,right))
                assert max(0,right-left)<=max(0,oldright-oldleft)
                total_damage+=max(0,right-left);canvas_damage+=max(0,oldright-oldleft);rows+=1
report=dict(passed=True,commit_cases=commit_cases,poses=76,groups=groups,row_calls=rows,
    exact_bound_commits=True,independent_damage_oracle=True,outward_quantization_pixels=2,margin_limit_pixels=30,empty_row_code=255,
    vertical_changes=True,removed_actors=True,wound_band_preserved=True,both_buffers=True,
    both_facings=True,abi_preserved=True,interrupts_unchanged=True,
    repair_bytes=total_damage,previous_canvas_bytes=canvas_damage,
    rom_sha256=hashlib.sha256((O/'BARBARIN.UZE').read_bytes()).hexdigest())
(R/'build/history-bounds-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report,indent=2))
