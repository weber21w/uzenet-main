"""Offline source graph -> register-allocated AVR assembly (no C backend).

Instruction templates are written for the ATmega644. Source calls use the AVR
hardware stack; AF/BC/DE/HL and both index pointers stay in AVR registers.
"""
from pathlib import Path
import lift_game as g
ROOT=g.ROOT;OUT=g.OUT;ROM=g.ROM
R=['r19','r18','r21','r20','r23','r22',None,'r16']
P={'bc':('r18','r19'),'de':('r20','r21'),'hl':('r22','r23'),'ix':('r28','r29'),'iy':('r26','r27'),'af':('r17','r16')}
PUBLIC=tuple(dict.fromkeys((*(p for p in g.ROOTS if p not in (0x11fc,0x55d2)),0x177b,0x591d,0x0ea0,0x0f0b)))
def ram(a):return f'wolf_game+{a-0xc000}'
def label(a):return f'wz_{a:04x}'
class Emitter:
    def __init__(self,pc,mask):self.pc=pc;self.mask=mask;self.lines=[];self.at=pc;self.idx=None;self.disp=None;self.serial=0
    def out(self,*lines):self.lines.extend(lines)
    def fresh(self):self.serial+=1;return f'.La_{self.pc:04x}_{self.serial}'
    def byte(self):v=ROM[self.at];self.at+=1;return v
    def word(self):a=self.byte();return a|(self.byte()<<8)
    def move(self,d,s):
        if d!=s:self.out(f'mov {d},{s}')
    def pair(self,p,lo='r24',hi='r25',virtual=False):
        a,b=P[p];self.move(lo,a);self.move(hi,b)
        if virtual and p in ('ix','iy'):self.out(f'subi {lo},lo8(wolf_game-0xc000)',f'sbci {hi},hi8(wolf_game-0xc000)')
    def setpair(self,p,lo='r24',hi='r25',virtual=False):
        a,b=P[p]
        if virtual and p in ('ix','iy'):self.out(f'subi {lo},lo8(-(wolf_game-0xc000))',f'sbci {hi},hi8(-(wolf_game-0xc000))')
        self.move(a,lo);self.move(b,hi)
    def imm_pair(self,p,v):
        a,b=P[p];value=ram(v) if p in ('ix','iy') else str(v)
        self.out(f'ldi {a},lo8({value})',f'ldi {b},hi8({value})')
    def address(self):
        if self.idx:
            if self.disp is None:
                d=self.byte();self.disp=d if d<128 else d-256
            a,b=P[self.idx];self.out(f'movw r30,{a}')
            if self.disp:self.out(f'subi r30,lo8({-self.disp})',f'sbci r31,hi8({-self.disp})')
        else:self.out('movw r30,r22')
    def load(self,n,d='r24'):
        if n!=6:self.move(d,R[n]);return
        if self.idx:
            if self.disp is None:
                v=self.byte();self.disp=v if v<128 else v-256
            if 0<=self.disp<64:
                if self.idx=='ix':self.out(f'ldd {d},Y+{self.disp}')
                else:self.out('movw r30,r26',f'ldd {d},Z+{self.disp}')
                return
        self.address()
        if self.idx:self.out(f'ld {d},Z')
        else:
            self.out('call wolf_rb');self.move(d,'r24')
    def store(self,n,s='r24'):
        if n!=6:self.move(R[n],s);return
        if self.idx:
            if self.disp is None:
                v=self.byte();self.disp=v if v<128 else v-256
            if 0<=self.disp<64:
                if self.idx=='ix':self.out(f'std Y+{self.disp},{s}')
                else:self.out('movw r30,r26',f'std Z+{self.disp},{s}')
                return
        self.address()
        if self.idx:self.out(f'st Z,{s}')
        else:
            self.move('r24',s);self.out('call wolf_wb')
    def carry(self):self.out('cp r1,r1','clc','sbrc r17,0','sec')
    def flags(self,n=0,preserve=0,h=None,csource='r0',szsource='r0',zero_c=False):
        mask=self.mask
        if not mask:return
        self.out('in r0,_SFR_IO_ADDR(SREG)')
        self.out(f'andi r17,{preserve&mask}' if preserve&mask else 'clr r17')
        for bit,sbit in ((1,0),(64,1),(128,2),(16,5)):
            if not mask&bit or preserve&bit or (bit==16 and h is not None) or (bit==1 and zero_c):continue
            src=csource if bit==1 else szsource
            self.out(f'bst {src},{sbit}',f'bld r17,{bit.bit_length()-1}')
        forced=(2 if n else 0)|(16 if h else 0)
        if forced&mask:self.out(f'ori r17,{forced&mask}')
    def cond(self,cc,ins):
        bit=(6,6,0,0,2,2,7,7)[cc]
        self.out(f'{"sbrc" if cc&1 else "sbrs"} r17,{bit}',ins)
    def incpair(self,p,delta):
        a,b=P[p];self.out(f'subi {a},lo8({-delta})',f'sbci {b},hi8({-delta})')
    def emit(self):
        prefix=self.byte()
        if prefix in (0xdd,0xfd):self.idx='ix' if prefix==0xdd else 'iy';op=self.byte()
        else:op=prefix
        if self.pc==0x1882:
            end=self.fresh();self.out('lds r24,secondary_sprites','tst r24',f'breq {end}',
                'ldd r22,Y+13','ldd r23,Y+14',f'lds r24,{ram(0xc103)}',f'lds r25,{ram(0xc104)}',
                'sub r22,r24','sbc r23,r25',f'sts {ram(0xc12e)},r23','ldi r24,0','ldi r17,64',
                'tst r23',f'breq {end}_save','ldi r24,1','ldi r17,1',f'{end}_save:',f'sts {ram(0xc121)},r24',f'jmp {label(0x1885)}',f'{end}:')
        if self.pc==0x1891:self.out('lds r24,secondary_sprites','sbrc r24,0',f'jmp {label(0x1894)}')
        if 0x40<=op<=0x7f:
            dst=(op>>3)&7;src=op&7
            if self.idx and (dst==6 or src==6):
                d=self.byte();self.disp=d if d<128 else d-256
            if dst!=6:self.load(src,R[dst])
            else:self.store(dst,R[src])
        elif op&0xc7==6:
            dst=(op>>3)&7
            if dst==6 and self.idx:
                d=self.byte();self.disp=d if d<128 else d-256
            self.out(f'ldi r24,{self.byte()}');self.store(dst)
        elif op&0xcf==1:self.imm_pair(self.idx if self.idx and (op>>4)&3==2 else g.R16[(op>>4)&3],self.word())
        elif op&0xc7 in (4,5):
            n=(op>>3)&7;self.load(n)
            if op&7==4:self.out('ldi r25,1','add r24,r25');self.flags(preserve=1)
            else:self.out('subi r24,1');self.flags(n=1,preserve=1)
            self.store(n)
        elif op&0xcf in (3,11):self.incpair(self.idx if self.idx and (op>>4)&3==2 else g.R16[(op>>4)&3],1 if op&15==3 else -1)
        elif op&0xcf==9:
            p=self.idx or 'hl';q=self.idx if self.idx and (op>>4)&3==2 else g.R16[(op>>4)&3]
            if p in ('ix','iy'):
                self.pair(p,virtual=True)
                qa,qb=P[q]
                if q==p:qa,qb='r24','r25'
                self.out(f'add r24,{qa}',f'adc r25,{qb}');self.flags(preserve=196);self.setpair(p,virtual=True)
            else:
                qa,qb=P[q];self.out(f'add r22,{qa}',f'adc r23,{qb}');self.flags(preserve=196)
        elif op in (2,0x12,0xa,0x1a):
            self.pair('bc' if op in (2,10) else 'de','r30','r31')
            if op in (2,0x12):self.move('r24','r16');self.out('call wolf_wb')
            else:self.out('call wolf_rb');self.move('r16','r24')
        elif op in (0x22,0x2a):
            addr=self.word();p=self.idx or 'hl';self.out(f'ldi r30,lo8({addr})',f'ldi r31,hi8({addr})')
            if op==0x22:self.pair(p,virtual=True);self.out('call wolf_ww')
            else:self.out('call wolf_rw');self.setpair(p,virtual=True)
        elif op in (0x32,0x3a):
            addr=self.word()
            if op==0x32 and addr==0xc105:
                kind=1 if self.pc in (0x1a42,0x1a66,0x234d,0x2360,0x5797) else 2 if self.pc in (0x1a31,0x1a55,0x2344,0x2357) else 0
                self.out(f'ldi r24,{kind}','call wolf_damage')
            elif 0xc000<=addr<0xc580:
                self.out(f'lds r16,{ram(addr)}' if op==0x3a else f'sts {ram(addr)},r16')
            else:
                self.out(f'ldi r30,lo8({addr})',f'ldi r31,hi8({addr})')
                if op==0x32:self.move('r24','r16');self.out('call wolf_wb')
                else:self.out('call wolf_rb');self.move('r16','r24')
        elif 0x80<=op<=0xbf or op&0xc7==0xc6:
            group=(op>>3)&7
            if op<0xc0:self.load(op&7)
            else:self.out(f'ldi r24,{self.byte()}')
            if group in (1,3):self.carry()
            instr=('add','adc','sub','sbc','and','eor','or','cp')[group]
            self.out(f'{instr} r16,r24');self.flags(n=group in (2,3,7),h=1 if group==4 else 0 if group in (5,6) else None,zero_c=group in (4,5,6))
        elif op in (0xc3,0xc2,0xca,0xd2,0xda,0xe2,0xea,0xf2,0xfa):
            addr=self.word();ins=f'jmp {label(addr)}'
            if op==0xc3:self.out(ins)
            else:self.cond((op>>3)&7,ins)
        elif op in (0x18,0x20,0x28,0x30,0x38,0x10):
            d=self.byte();addr=self.at+(d if d<128 else d-256);ins=f'jmp {label(addr)}'
            if op==0x18:self.out(ins)
            elif op==0x10:
                skip=self.fresh();self.out('dec r19',f'breq {skip}',ins,f'{skip}:')
            else:self.cond((op>>3)&3,ins)
        elif op==0xcd or op&0xc7==0xc4:
            addr=self.word()
            if addr==0x6006:
                ins='sts wolf_audio_request,r16'
                if op==0xcd:self.out(ins)
                else:self.cond((op>>3)&7,ins)
            elif addr not in g.HOOKS:
                ins=f'call {label(addr)}'
                if op==0xcd:self.out(ins)
                else:self.cond((op>>3)&7,ins)
        elif op==0xc9 or op&0xc7==0xc0:
            if op==0xc9:self.out('ret')
            else:self.cond((op>>3)&7,'ret')
        elif op==0xe9:
            table,count=g.JUMPS[self.pc]
            for i in range(count):
                addr=g.word(table+i*2);skip=self.fresh()
                self.out(f'cpi r22,lo8({addr})',f'ldi r24,hi8({addr})','cpc r23,r24',f'brne {skip}',f'jmp {label(addr)}',f'{skip}:')
            self.out('ldi r24,2',f'sts wolf_game+0x584,r24',f'sts wolf_game+0x582,r22',f'sts wolf_game+0x583,r23','ret')
        elif op&0xcf in (0xc1,0xc5):
            p=('bc','de',self.idx or 'hl','af')[(op>>4)&3]
            if op&15==5:
                if p in ('ix','iy'):self.pair(p,virtual=True);lo,hi='r24','r25'
                else:lo,hi=P[p]
                self.out(f'push {hi}',f'push {lo}')
            else:
                if p in ('ix','iy'):self.out('pop r24','pop r25');self.setpair(p,virtual=True)
                else:
                    lo,hi=P[p];self.out(f'pop {lo}',f'pop {hi}')
        elif op==0xeb:self.out('mov r24,r22','mov r22,r20','mov r20,r24','mov r24,r23','mov r23,r21','mov r21,r24')
        elif op in (7,15,23,31):
            left=op in (7,23);self.out(f'bst {"r17,0" if op in (23,31) else "r16,7" if left else "r16,0"}',f'{"lsl" if left else "lsr"} r16',f'bld r16,{0 if left else 7}')
            self.flags(preserve=196,h=0)
        elif op==0x27:
            # Decimal adjust has no AVR equivalent. Preserve source carry/N,
            # compute the correction and materialize only live output flags.
            one,two,three,four,five=[self.fresh() for _ in range(5)]
            self.out('mov r15,r16','ldi r24,0','sbrc r17,4',f'rjmp {one}',
                'sbrc r17,1',f'rjmp {two}','mov r25,r16','andi r25,15','cpi r25,10',f'brlo {two}',
                f'{one}:','ldi r24,6',f'{two}:','sbrc r17,0',f'rjmp {three}',
                'sbrc r17,1',f'rjmp {four}','cpi r16,154',f'brlo {four}',
                f'{three}:','ori r24,96','ori r17,1',f'{four}:','sbrc r17,1',f'rjmp {five}',
                'add r16,r24',f'rjmp {five}_done',f'{five}:','sub r16,r24',f'{five}_done:',
                'andi r17,3','eor r15,r16','bst r15,4','bld r17,4','tst r16','in r0,_SFR_IO_ADDR(SREG)',
                'bst r0,1','bld r17,6','bst r0,2','bld r17,7',f'andi r17,{self.mask}')
        elif op==0x2f:
            self.out('com r16')
            if self.mask:self.out('ori r17,18',f'andi r17,{self.mask}')
        elif op==0x37:
            if self.mask:
                self.out(f'andi r17,{196&self.mask}')
                if self.mask&1:self.out('ori r17,1')
        elif op==0x3f:
            if self.mask:
                yes,done=self.fresh(),self.fresh();self.out('bst r17,0',f'andi r17,{196&self.mask}',f'brtc {yes}')
                if self.mask&16:self.out('ori r17,16')
                self.out(f'rjmp {done}',f'{yes}:')
                if self.mask&1:self.out('ori r17,1')
                self.out(f'{done}:')
        elif op in (0,0xf3,0xfb):pass
        elif op==0xcb:
            if self.idx:
                d=self.byte();self.disp=d if d<128 else d-256
            cb=self.byte();n=6 if self.idx else cb&7;group=cb>>6;bit=(cb>>3)&7;self.load(n)
            if group==1:
                self.out(f'andi r24,{1<<bit}')
                self.flags(preserve=1,h=1)
                if bit!=7 and self.mask&128:self.out('andi r17,127')
            elif group in (2,3):self.out(f'{"andi" if group==2 else "ori"} r24,{255^(1<<bit) if group==2 else 1<<bit}');self.store(n)
            else:
                if bit in (0,1,2,3):self.out(f'bst {"r17,0" if bit in (2,3) else "r24,7" if bit==0 else "r24,0"}')
                self.out(f'{"lsl" if bit in (0,2,4,6) else "asr" if bit==5 else "lsr"} r24')
                if bit in (0,1,2,3):self.out(f'bld r24,{0 if bit in (0,2) else 7}')
                self.out('in r0,_SFR_IO_ADDR(SREG)')
                if bit==6:self.out('ori r24,1')
                if self.mask:
                    self.out('tst r24','in r25,_SFR_IO_ADDR(SREG)','clr r17')
                    for mask,src,sbit,dst in ((1,'r0',0,0),(64,'r25',1,6),(128,'r25',2,7)):
                        if self.mask&mask:self.out(f'bst {src},{sbit}',f'bld r17,{dst}')
                self.store(n)
        elif op==0xed:
            ed=self.byte()
            if ed&0xcf in (0x43,0x4b):
                p=g.R16[(ed>>4)&3];addr=self.word();self.out(f'ldi r30,lo8({addr})',f'ldi r31,hi8({addr})')
                if ed&15==3:self.pair(p);self.out('call wolf_ww')
                else:self.out('call wolf_rw');self.setpair(p)
            elif ed&0xcf in (0x42,0x4a):
                p=g.R16[(ed>>4)&3];lo,hi=P[p];sub=ed&15==2;self.carry()
                self.out(f'{"sbc" if sub else "adc"} r22,{lo}',f'{"sbc" if sub else "adc"} r23,{hi}')
                if self.mask:
                    self.out('in r0,_SFR_IO_ADDR(SREG)','mov r24,r22','or r24,r23','in r25,_SFR_IO_ADDR(SREG)','clr r17')
                    for mask,src,sbit,dst in ((1,'r0',0,0),(64,'r25',1,6),(128,'r0',2,7),(16,'r0',5,4)):
                        if self.mask&mask:self.out(f'bst {src},{sbit}',f'bld r17,{dst}')
                    if sub and self.mask&2:self.out('ori r17,2')
            elif ed==0x44:self.out('neg r16');self.flags(n=1)
            elif ed in (0xb0,0xb8,0xa0,0xa8):
                loop=self.fresh();self.out(f'{loop}:','movw r30,r22','call wolf_rb','movw r30,r20','call wolf_wb')
                direction=-1 if ed in (0xb8,0xa8) else 1
                self.incpair('hl',direction);self.incpair('de',direction);self.incpair('bc',-1)
                if ed&16:self.out(f'brne {loop}')
                if self.mask:self.out(f'andi r17,{193&self.mask}')
            else:raise ValueError(('ED',hex(self.pc),hex(ed)))
        else:raise ValueError(('Opcode',hex(self.pc),hex(op)))
        return self.lines

def generate():
    instructions={};todo=list(g.ROOTS)
    while todo:
        pc=todo.pop()
        if pc in instructions:continue
        i=g.decode(pc);instructions[pc]=i;todo+=i['targets']
        if not i['stop']:todo.append(i['next'])
    live=g.analyse_flags(instructions)
    all_instructions=instructions
    actual={};todo=list(PUBLIC)
    while todo:
        pc=todo.pop()
        if pc in actual:continue
        i=all_instructions[pc];actual[pc]=i
        if pc in (0x0ea0,0x0f0b,0x54b6):continue
        todo+=i['targets']
        if not i['stop']:todo.append(i['next'])
    instructions=actual
    # Keep a transient AVR arithmetic condition in SREG when its sole user
    # is the following source branch and no flags survive that branch.
    # Branch labels with any other source predecessor stay unfused. This
    # avoids materializing a dead Z80 flag byte without changing game ticks.
    branch_ops={0xc0:('ne','ret'),0xc8:('eq','ret'),0xd0:('cc','ret'),0xd8:('cs','ret'),
                0xc2:('ne','jump'),0xca:('eq','jump'),0xd2:('cc','jump'),0xda:('cs','jump'),
                0x20:('ne','jump'),0x28:('eq','jump'),0x30:('cc','jump'),0x38:('cs','jump')}
    incoming=set(PUBLIC)|{t for i in instructions.values()for t in i['targets']}
    fused={}
    for pc,i in instructions.items():
        following=i['next'];op=ROM[pc]
        if following not in instructions or following in incoming or ROM[following]not in branch_ops:continue
        if not (0x80<=op<=0xbf or op&0xc7==0xc6):continue
        use=g.flag_info(following,0)[0];group=(op>>3)&7
        if live[following]or live[pc]!=use or use not in (1,64):continue
        if use==1 and group in (4,5,6):continue # AVR logical ops retain C.
        fused[pc]=following
    fused_consumers=set(fused.values())
    text=['/* Offline AVR instruction templates; no runtime opcode decoder. */','#include <avr/io.h>', '.section .text.wolf_native,"ax",@progbits','.global WolfNativeAsm','.type WolfNativeAsm,@function','WolfNativeAsm:']
    saved=list(range(2,18))+[28,29]
    text += [f'push r{r}' for r in saved]
    text += ['push r24']
    for off,reg in enumerate((16,17,19,18,21,20,23,22)) :text.append(f'lds r{reg},cpu+{off}')
    text += ['lds r28,cpu+9','lds r29,cpu+10','subi r28,lo8(-(wolf_game-0xc000))','sbci r29,hi8(-(wolf_game-0xc000))',
             'lds r26,cpu+11','lds r27,cpu+12','subi r26,lo8(-(wolf_game-0xc000))','sbci r27,hi8(-(wolf_game-0xc000))','pop r24']
    for i,pc in enumerate(PUBLIC):text += [f'cpi r24,{i}',f'brne .Lentry_{i}',f'call {label(pc)}','rjmp .Lnative_done',f'.Lentry_{i}:']
    text += ['.Lnative_done:']
    for off,reg in enumerate((16,17,19,18,21,20,23,22)):text.append(f'sts cpu+{off},r{reg}')
    for lo,hi,off in ((28,29,9),(26,27,11)):
        text += [f'subi r{lo},lo8(wolf_game-0xc000)',f'sbci r{hi},hi8(wolf_game-0xc000)',f'sts cpu+{off},r{lo}',f'sts cpu+{off+1},r{hi}']
    text += ['clr r1']+[f'pop r{r}' for r in reversed(saved)]+['ret','.size WolfNativeAsm,.-WolfNativeAsm']
    ordered=sorted(instructions)
    for index,pc in enumerate(ordered):
        if pc in fused_consumers:continue
        text += [f'.global {label(pc)}',f'{label(pc)}:']
        if pc in (0x0ea0,0x0f0b,0x54b6):
            text.append('jmp '+{0x0ea0:'wolf_emit',0x0f0b:'wolf_clear',0x54b6:'wolf_heal'}[pc]);continue
        if pc in fused:
            following=fused[pc];condition,kind=branch_ops[ROM[following]]
            opposite={'ne':'eq','eq':'ne','cc':'cs','cs':'cc'}[condition]
            text+=Emitter(pc,0).emit()+[f'.global {label(following)}',f'{label(following)}:',f'br{opposite} .Lfused_{pc:04x}']
            text+=['ret'if kind=='ret'else f'jmp {label(instructions[following]["targets"][0])}',f'.Lfused_{pc:04x}:']
            next_pc=instructions[following]['next']
            if index+2==len(ordered)or ordered[index+2]!=next_pc:text.append(f'jmp {label(next_pc)}')
            continue
        text += Emitter(pc,live[pc]).emit()
        # Sorted source addresses are also native fall-through addresses.
        i=instructions[pc]
        if not i['stop'] and (index+1==len(ordered) or ordered[index+1]!=i['next']):text.append(f'jmp {label(i["next"])}')
    # Relax only this foreground module. Video and UART instructions retain
    # their exact cycle budgets; shortening native calls changes no source ticks.
    for _ in range(4):
        offsets={};at=0;positions=[]
        for line in text:
            positions.append(at);s=line.strip()
            if s.endswith(':'):offsets[s[:-1]]=at
            elif s and not s.startswith(('.', '#','/*','*')):
                at+=4 if s.split()[0] in ('call','jmp','lds','sts') else 2
        changed=0
        for n,line in enumerate(text):
            p=line.split()
            if len(p)==2 and p[0] in ('call','jmp') and p[1] in offsets and abs(offsets[p[1]]-positions[n]-2)<3800:
                text[n]=('rcall 'if p[0]=='call'else 'rjmp ')+p[1];changed+=1
        if not changed:break
    from compact_native import compact
    text=compact(text)
    (OUT/'game_avr.s').write_text('\n'.join(text)+'\n')
    api=['extern void WolfNativeAsm(uint8_t);']+[f'static void n_{pc:04x}(void){{WolfNativeAsm({i});}}' for i,pc in enumerate(PUBLIC)]
    (OUT/'game_api.inc').write_text('\n'.join(api)+'\n')
    # Put the unaligned 192-byte atlas index before the page-aligned ROM
    # tables. It fills their alignment gap instead of forcing another HUD
    # alignment page afterward. Runtime lookups and table contents are equal.
    data=['.section .progmem.wolf_atlas_pages,"a",@progbits',
          '.global wolf_atlas_pages','wolf_atlas_pages:',
          '.word '+','.join(str(0xa140+(i//3)*512+(i%3)*64) for i in range(96)),
          '.section .progmem.wolf_rom,"a",@progbits']
    regions=[('wolf_stage_tables',0x8000,0xaa00),('wolf_effect_tables',0x5200,0x5a00)]+[(f'wolf_rom_{p:04x}',p,p+256) for p in (0xb00,0xe00,0x1400,0x1800,0x1c00,0x2000,0x2300,0x2500,0x2b00)]
    for name,start,end in regions:
        data += [f'.global {name}',f'{name}:']
        for at in range(start,end,32):data.append('.byte '+','.join(map(str,ROM[at:min(at+32,end)])))
    for name,values in (('wolf_keep_mask',bytes(255^((240 if v&240 else 0)|(15 if v&15 else 0)) for v in range(256))),):
        data += ['.balign 256',f'.global {name}',f'{name}:']
        for at in range(0,len(values),32):data.append('.byte '+','.join(map(str,values[at:at+32])))
    (OUT/'game_avr_data.s').write_text('\n'.join(data)+'\n')
    print('AVR source instructions',len(instructions),'assembly lines',len(text),'fused conditions',len(fused))
if __name__=='__main__':generate()
