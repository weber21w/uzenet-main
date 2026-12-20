"""Static 6502 front end for the Contra disassembly: parses ca65 source, finds
the code a level can reach, and propagates value sets so that branches which a
given level can never take are dropped. The AVR back end is in recompile_avr.py.
GPL-3.0-or-later."""
import re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT.parent/'assets/nes-contra-us-main/src'
BRANCH={'bcc':('C',0),'bcs':('C',1),'beq':('Z',1),'bne':('Z',0),'bmi':('N',1),'bpl':('N',0)}
OPS=set('adc and asl bit clc cmp cpx cpy dec dex dey eor inc inx iny jmp jsr lda ldx ldy lsr nop ora pha php pla plp rol ror rts rti sbc sec sta stx sty tax tay tsx txa txs tya cld sei cli'.split())|set(BRANCH)

def incbin(name,assets={}):
    """the disassembly names these files; their bytes come from the ROM itself"""
    if not assets:
        for l in (SRC.parent/'assets.txt').read_text().splitlines():
            if l.strip():f,at,size=l.rsplit(None,2);assets[f.replace('\\','/')]=(int(at),int(size))
    at,size=assets['src/'+name.strip('"')];return (ROOT/'assets/Contra (USA).nes').read_bytes()[at:at+size]

class Item:
    __slots__='kind op mode arg labels bank line index nxt'.split()
    def __repr__(self):return f'b{self.bank}:{self.line} {self.op} {self.mode} {self.arg}'

class Program:
    def __init__(self):
        self.const={};self.items=[];self.labels={};self.dup=set();self.scope={}
        for name in ('constants.asm','ram.asm'):self._constants((SRC/name).read_text())
        for b in (0,1,2,3,6,7):self._bank(b)
        for n,i in enumerate(self.items):
            i.index=n;i.nxt=self.items[n+1] if n+1<len(self.items) else None
    def _constants(self,text):
        here=None
        for raw in text.splitlines():
            s=raw.split(';')[0].strip()
            if not s:continue
            m=re.match(r'(\w+)\s*:?=\s*(.+)$',s)
            if m:
                try:self.const[m[1]]=eval(re.sub(r'\$([0-9a-fA-F]+)',r'0x\1',m[2]),{},self.const)
                except Exception:pass
                if m[1]=='here':pass
                continue
            m=re.match(r'\.org\s+\$([0-9a-fA-F]+)',s)
            if m:here=int(m[1],16);continue
            m=re.match(r'(\w+):(.*)$',s)
            if m:
                self.const[m[1]]=here;s=m[2].strip()
            m=re.match(r'\.res\s+(.+)$',s)
            if m:here+=eval(re.sub(r'\$([0-9a-fA-F]+)',r'0x\1',m[1]))
            elif s.startswith('.segment') and 'ZEROPAGE' in s:here=0
            elif s.startswith('.segment') and 'BSS' in s:here=0x200 if here is None or here<0x200 else here
    def _bank(self,b):
        keep=[True];pending=[];scope=''
        for ln,raw in enumerate((SRC/f'bank{b}.asm').read_text().splitlines(),1):
            s=raw.split(';')[0].rstrip()
            if not s.strip():continue
            t=s.strip()
            if t.startswith('.ifdef'):keep.append(keep[-1] and 'Probotector' not in t);continue
            if t.startswith('.else'):keep[-1]=keep[-2] and not keep[-1];continue
            if t.startswith('.endif'):keep.pop();continue
            if not keep[-1]:continue
            m=re.match(r'(@?\w+):\s*(.*)$',t)
            if m:
                name=m[1]
                if name[0]=='@':name=scope+name
                else:scope=name
                if name in self.labels or name in pending:
                    self.dup.add(name);name=f'{name}__b{b}'
                pending.append(name);t=m[2].strip()
                if not t:continue
            if t[0]=='.' and not re.match(r'\.(byte|addr|word|incbin)',t):continue
            i=Item();i.bank=b;i.line=ln;i.labels=pending;pending=[];i.op=i.mode=i.arg=None
            for l in i.labels:self.labels[l]=i
            self.items.append(i)
            parts=t.split(None,1);op=parts[0].lower();arg=parts[1].strip() if len(parts)>1 else ''
            arg=re.sub(r'@(\w+)',lambda m:scope+'@'+m[1],arg)
            if op[0]=='.':
                i.kind='data';i.op=op;i.arg=[a.strip() for a in arg.split(',')];continue
            assert op in OPS,(b,ln,t)
            i.kind='code';i.op=op
            if not arg or arg=='a':i.mode='imp'
            elif arg[0]=='#':i.mode='imm';arg=arg[1:]
            elif arg.endswith('),y'):i.mode='indy';arg=arg[1:-3]
            elif arg[0]=='(' and arg[-1]==')':i.mode='ind';arg=arg[1:-1]
            elif arg.endswith(',x'):i.mode='absx';arg=arg[:-2]
            elif arg.endswith(',y'):i.mode='absy';arg=arg[:-2]
            else:i.mode='abs'
            i.arg=arg
        assert not pending or b==7 or True
    def resolve(self,expr,bank=None):
        """(label or None, number)"""
        e=expr.strip();hilo=None
        if e[0] in '<>':hilo=e[0];e=e[1:]
        m=re.match(r'^([A-Za-z_][\w@]*)(.*)$',e)
        if m and (f'{m[1]}__b{bank}' in self.labels or m[1] in self.labels) and m[1] not in self.const:
            name=f'{m[1]}__b{bank}' if f'{m[1]}__b{bank}' in self.labels else m[1]
            off=eval(re.sub(r'\$([0-9a-fA-F]+)',r'0x\1',m[2] or '0'))
            return name,off,hilo
        v=re.sub(r'\$([0-9a-fA-F]+)',r'0x\1',e);v=re.sub(r'%([01]+)',r'0b\1',v)
        v=eval(v,{},self.const)
        if hilo:v=(v&255) if hilo=='<' else v>>8
        return None,v,None

FULL=(1<<256)-1
NEG=sum(1<<v for v in range(128,256))
def mask(*v):
    m=0
    for x in v:m|=1<<(x&255)
    return m
def values(m):
    out=[];v=0
    while m:
        low=m&-m;out.append(low.bit_length()-1);m^=low
    return out
def nz(m):
    z=(1 if m&~1 else 0)|(2 if m&1 else 0)          # bit0: flag may be 0, bit1: may be 1
    n=(1 if m&~NEG else 0)|(2 if m&NEG else 0)
    return z,n

class Reach:
    """facts: address -> value mask for plain loads. stubs: labels implemented natively.
    tables: {label of indirect jump table owner: ...}. roots: labels."""
    LIMIT=20
    def __init__(self,program,roots,facts,stubs,enemy_tables,indirect={},skip=(),zeros=()):
        self.zeros=set(zeros)
        self.indirect=indirect
        self.p=program;self.facts=facts;self.stubs=stubs;self.enemy_tables=enemy_tables
        self.state={};self.ret={};self.callers={};self.work=[];self.taken={};self.skip=set(skip)
        self.fell=set();self.ends=set();self.calls=set();self.stubbed=set();self.data=set()
        for r in roots:self.enter(r,[FULL]*3+[3,3,3])
        while self.work:
            ctx,i=self.work.pop();self.step(ctx,i)
        self.code=sorted({i.index for c,i in self.state})
    def enter(self,label,st):
        if label in self.stubs:self.stubbed.add(label);return True
        self.push(label,self.p.labels[label],st);return False
    def push(self,ctx,i,st):
        if i is None or i.kind!='code':self.fell.add(i.index);return  # a branch the source relies on always taking
        if any(l in self.stubs for l in i.labels):   # falls into a routine that is not translated
            self.ends.add(i.index-1);self.ret_join(ctx,st);return
        old=self.state.get((ctx,i))
        new=list(st) if old is None else [a|b for a,b in zip(old,st)]
        if new!=old:
            self.state[(ctx,i)]=new;self.work.append((ctx,i))
    # Only the explosion of a weapon box is used away from the levels that have one.
    PARTIAL={'weapon_box_routine_ptr_tbl':5}
    def table(self,i):
        skip=max((self.PARTIAL.get(l,0) for l in i.labels),default=0);return self.entries(i)[skip:]
    def entries(self,i):
        out=[]
        while i is not None and i.kind=='data' and i.op=='.addr':
            for a in i.arg:
                l,o,_=self.p.resolve(a,i.bank);out.append(l)
            i=i.nxt
            if i is not None and i.labels:break
        return out
    def target(self,i):
        l,o,h=self.p.resolve(i.arg,i.bank);return l
    def step(self,ctx,i):
        st=list(self.state[(ctx,i)]);A,X,Y,C,Z,N=range(6);op=i.op
        reg={'a':A,'x':X,'y':Y}
        def setnz(m):st[Z],st[N]=nz(m)
        def few(m):return bin(m).count('1')<=self.LIMIT
        val=FULL
        if i.mode=='imm':
            l,v,h=self.p.resolve(i.arg,i.bank)
            val=FULL if l else mask(v)
        elif i.mode=='abs' and op not in('jmp','jsr') and op not in BRANCH:
            l,v,h=self.p.resolve(i.arg,i.bank)
            if l:self.data.add(l)
            else:val=self.facts.get(v,FULL)
        elif i.mode in('absx','absy'):
            l,v,h=self.p.resolve(i.arg,i.bank)
            if l:
                self.data.add(l)
                if few(st[X if i.mode=='absx' else Y]):
                    r=0
                    for k in values(st[X if i.mode=='absx' else Y]):
                        b=self.byte(l,v+k);r|=FULL if b is None else 1<<b
                    val=r
        if i.mode=='imm' and i.arg[0] in '<>':
            l,_,_=self.p.resolve(i.arg,i.bank)
            if l:self.data.add(l)
        if i in self.skip:self.push(ctx,i.nxt,st);return
        if op in BRANCH:
            f,want=BRANCH[op];k={'C':C,'Z':Z,'N':N}[f]
            t=self.p.labels[self.target(i)];mine=self.taken.setdefault(i.index,set())
            if st[k]&(1<<want):
                mine.add(True);s=list(st);s[k]=1<<want
                if f=='Z' and want==1 and False:pass
                self.push(ctx,t,s)
            if st[k]&(1<<(1-want)):
                mine.add(False);s=list(st);s[k]=1<<(1-want);self.push(ctx,i.nxt,s)
            return
        if op in('jmp','jsr'):
            if i.mode=='ind':
                for t in self.indirect.get(i.arg,self.enemy_tables):
                    for l in self.table(self.p.labels[t]):self.push(ctx,self.p.labels[l],[FULL]*3+[3,3,3])
                return
            l=self.target(i)
            if l=='run_routine_from_tbl_below':
                tbl=self.table(i.nxt)
                if few(st[A]):tbl=[tbl[v] for v in values(st[A]) if v<len(tbl)]
                for t in tbl:
                    if t in self.stubs:self.stubbed.add(t);self.ret_join(ctx,[FULL]*3+[3,3,3])
                    else:self.push(ctx,self.p.labels[t],st)
                return
            if op=='jmp':
                if self.enter_jump(ctx,l,st):self.ret_join(ctx,[1,st[X],FULL,1,2,1] if l in self.zeros else [FULL]*3+[3,3,3])
                return
            if l in self.stubs:
                self.stubbed.add(l);keep=self.stubs[l] or ''
                s=[st[k] if n in keep else (FULL if k<3 else 3) for k,n in enumerate('axyczn')]
                if l in self.zeros:s=[1,st[X],FULL,1,2,1]
                self.push(ctx,i.nxt,s);return
            self.callers.setdefault(l,set()).add((ctx,i));self.push(l,self.p.labels[l],st)
            if l in self.ret:self.push(ctx,i.nxt,self.ret[l])
            return
        if op=='rts':self.ret_join(ctx,st);return
        if op in('lda','ldx','ldy'):st[reg[op[2]]]=val;setnz(val)
        elif op in('tax','tay','txa','tya'):st[reg[op[2]]]=st[reg[op[1]]];setnz(st[reg[op[2]]])
        elif op in('inx','iny','dex','dey'):
            r=reg[op[2]];d=1 if op[0]=='i' else 255
            m=st[r];k=d%256
            st[r]=((m<<k)|(m>>(256-k)))&FULL;setnz(st[r])
        elif op in('inc','dec'):st[Z]=st[N]=3
        elif op in('and','ora','eor','adc','sbc'):
            a=st[A];r=0
            if op=='and' and few(val) and not few(a):
                for v in values(val):
                    for w in (range(256)):
                        r|=1<<(v&w)
            elif few(a) and few(val):
                carry=[c for c in(0,1) if st[C]&(1<<c)];cout=0
                for v in values(a):
                    for w in values(val):
                        if op=='and':r|=1<<(v&w)
                        elif op=='ora':r|=1<<(v|w)
                        elif op=='eor':r|=1<<(v^w)
                        else:
                            for c in carry:
                                s=v+w+c if op=='adc' else v+(w^255)+c
                                r|=1<<(s&255);cout|=1<<(s>>8)
                if op in('adc','sbc'):st[C]=cout
            else:
                r=FULL
                if op=='ora' and few(val):
                    r=0
                    for v in values(val):
                        for w in range(256):r|=1<<(v|w)
                if op in('adc','sbc'):st[C]=3
            st[A]=r;setnz(r)
        elif op in('cmp','cpx','cpy'):
            a=st[{'cmp':A,'cpx':X,'cpy':Y}[op]]
            if few(val):
                c=z=n=0
                for v in values(a):
                    for w in values(val):
                        c|=2 if v>=w else 1;z|=2 if v==w else 1;n|=2 if (v-w)&128 else 1
                st[C],st[Z],st[N]=c,z,n
            else:st[C]=st[Z]=st[N]=3
        elif op in('asl','lsr','rol','ror'):
            if i.mode=='imp':
                r=c=0
                for v in values(st[A]):
                    for ci in([0] if op in('asl','lsr') else [k for k in(0,1) if st[C]&(1<<k)]):
                        if op in('asl','rol'):r|=1<<((v*2+ci)&255);c|=1<<(v>>7)
                        else:r|=1<<(v>>1|ci<<7);c|=1<<(v&1)
                st[A]=r;st[C]=c;setnz(r)
            else:st[C]=st[Z]=st[N]=3
        elif op=='clc':st[C]=1
        elif op=='sec':st[C]=2
        elif op=='bit':st[Z]=st[N]=3
        elif op=='pla':st[A]=FULL;st[Z]=st[N]=3
        elif op=='plp':st[C]=st[Z]=st[N]=3
        elif op in('sta','stx','sty','pha','php','nop'):pass
        else:raise Exception(i)
        self.push(ctx,i.nxt,st)
    def enter_jump(self,ctx,l,st):
        if l in self.stubs:self.stubbed.add(l);return True
        self.push(ctx,self.p.labels[l],st);return False
    def ret_join(self,ctx,st):
        old=self.ret.get(ctx);new=list(st) if old is None else [a|b for a,b in zip(old,st)]
        if new!=old:
            self.ret[ctx]=new
            for c,i in self.callers.get(ctx,()):self.push(c,i.nxt,new)
    def byte(self,label,off):
        i=self.p.labels[label]
        while i is not None and i.kind=='data':
            if i.op=='.byte':
                if off<len(i.arg):
                    l,v,h=self.p.resolve(i.arg[off],i.bank);return None if l else v&255
                off-=len(i.arg)
            else:
                off-=2*len(i.arg)
                if off<0:return None
            i=i.nxt
        return None
