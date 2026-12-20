"""AVR back end for recompile.py. The 6502's A, X and Y and the busiest zero-page
cells live in AVR registers; enemy, bullet and player arrays become structures
reached through Y (index X) or Z (index Y). Flags stay in SREG as long as
possible: C may be held inverted after a compare, N and Z may be rebuilt from
the register that produced them. GPL-3.0-or-later."""
from recompile import BRANCH,incbin,values
RA,RX,RY='r24','r16','r17'
ZP={0x08:'r20',0x09:'r21',0x0a:'r22',0x0b:'r23',0x00:'r2',0x01:'r3',0x04:'r4',0x05:'r5',0x0e:'r6',0x0f:'r7',
    0x10:'r8',0x11:'r9',0x12:'r10',0x13:'r11',0x0c:'r12',0x17:'r13',0x06:'r14',0x07:'r15'}
HIGH={'r%d'%n for n in range(16,32)}

class Ram:
    """Address map: registers, structures (kind, field) and single bytes."""
    def __init__(self,players,enemies,bullets):
        self.kinds={}
        for kind,bases,count in(('P',players,2),('E',enemies,16),('B',bullets,16)):
            self.kinds[kind]=dict(fields={b:n for n,b in enumerate(bases)},count=count,stride=len(bases))
        self.single={}
    def struct(self,addr):
        for k,v in self.kinds.items():
            if addr in v['fields']:return k,v['fields'][addr]
        return None
    def place(self,addr):
        """symbol expression for a fixed address"""
        for k,v in self.kinds.items():
            for b,n in v['fields'].items():
                if b<=addr<b+v['count']:return f"nes_{k}+{n+v['stride']*(addr-b)}"
        self.single[addr]=1
        return f'nes_{addr:03x}'
    def plain(self,addr,size):
        for k in range(size):self.single[addr+k]=1
        return f'nes_{addr:03x}'

class Gen:
    streams=False
    unused=set()   # data labels a program never asks for
    def __init__(self,p,r,ram,custom,removed,plain,preserve,noop):
        self.noop=noop
        self.p=p;self.r=r;self.ram=ram;self.custom=custom;self.plain=plain;self.preserve=preserve
        self.live=set(r.code)-removed;self.removed=removed
        self.joint={}
        for (c,i),s in r.state.items():
            o=self.joint.get(i.index);self.joint[i.index]=list(s) if o is None else [a|b for a,b in zip(o,s)]
        self.ctxs={}
        for c,i in r.state:self.ctxs.setdefault(i.index,set()).add(c)
        self.edges();self.out=[];self.helpers=set();self.datalabels=set(r.data);self.liveness();self.pointers()
    # ---- graph
    def stub(self,l):return l in self.r.stubs or l in self.custom
    def edges(self):
        p,r=self.p,self.r;self.succ={};self.call={};self.rets={};self.disp={}
        for n in self.live:
            i=p.items[n];s=[]
            if i.op in BRANCH:
                t=p.labels[r.target(i)].index
                if True in r.taken[n]:s.append(t)
                if False in r.taken[n] and i.nxt.kind=='code':s.append(n+1)
            elif i.op=='jmp' and i.mode=='ind':s+=self.ind(i)
            elif i.op=='jmp':
                l=r.target(i)
                if self.stub(l):self.call[n]=l
                else:s.append(p.labels[l].index)
            elif i.op=='jsr':
                l=r.target(i)
                if l=='run_routine_from_tbl_below':
                    a=self.joint[n][0];tbl=r.table(i.nxt)
                    if bin(a).count('1')<=r.LIMIT:tbl=[tbl[v] if v in values(a) else None for v in range(min(len(tbl),max(values(a))+1))]
                    self.disp[n]=tbl;s+=[p.labels[t].index for t in tbl if t and not self.stub(t)]
                elif self.stub(l):self.call[n]=l;s.append(n+1)
                else:self.call[n]=l
            elif i.op!='rts' and n not in r.ends:s.append(n+1)
            self.succ[n]=[x for x in s]
        for c,callers in r.callers.items():
            self.rets[c]={i.index+1 for _,i in callers if i.index in self.live and i.index not in r.ends}
            for k in callers:
                if k[1].index in r.ends:self.tail=getattr(self,'tail',{});self.tail.setdefault(c,set()).add(k[1].index)
    def ind(self,i):return [self.p.labels[l].index for t in self.r.indirect[i.arg] for l in self.r.table(self.p.labels[t])]
    # ---- liveness: A X Y C F(N,Z)
    def effect(self,n):
        """(uses, defs) over AXYCF"""
        i=self.p.items[n];op=i.op;u=set();d=set()
        if i.mode=='absx':u.add('X')
        if i.mode in('absy','indy'):u.add('Y')
        if op in BRANCH:
            if len(self.r.taken[n])==2:u.add('C' if BRANCH[op][0]=='C' else 'F')
            return u,d
        if n in self.disp:return {'A'},{'C','F'}
        if n in self.call:
            l=self.call[n]
            if l in self.noop:return u,d
            if self.stub(l):
                keep=self.preserve.get(l,'');
                return set(self.custom.get(l,('','AXY'))[1]),{k for k in 'AXYCF' if k.lower() not in keep}
            return u,d
        if op in('lda','ldx','ldy'):d|={op[2].upper(),'F'}
        elif op in('sta','stx','sty'):
            if not self.zero(n):u.add(op[2].upper())
        elif op in('tax','tay','txa','tya'):u.add(op[1].upper());d|={op[2].upper(),'F'}
        elif op in('inx','iny','dex','dey'):u.add(op[2].upper());d.add('F')
        elif op in('inc','dec'):d.add('F')
        elif op in('and','ora','eor'):u.add('A');d|={'F'}
        elif op in('adc','sbc'):
            u.add('A');d|={'F','C'}
            if bin(self.joint[n][3]).count('1')==2:u.add('C')
        elif op in('cmp','cpx','cpy'):u.add({'cmp':'A','cpx':'X','cpy':'Y'}[op]);d|={'F','C'}
        elif op in('asl','lsr','rol','ror'):
            if i.mode=='imp':u.add('A')
            if op in('rol','ror'):u.add('C')
            d|={'C','F'}
        elif op in('clc','sec'):d.add('C')
        elif op=='pha':u.add('A')
        elif op=='pla':d|={'A','F'}
        elif op=='php':u|={'C','F'}
        elif op=='plp':d|={'C','F'}
        return u,d
    def zero(self,n):
        i=self.p.items[n];k={'a':0,'x':1,'y':2}[i.op[2]]
        return i.op in('sta','stx','sty') and self.joint[n][k]==1
    def flow_out(self,n,lin):
        i=self.p.items[n];o=set()
        for s in self.succ[n]:o|=lin.get(s,set())
        if n in self.call:
            l=self.call[n]
            if not self.stub(l):
                return set(lin.get(self.p.labels[l].index,set()))
            if i.op=='jmp':o|=self.retlive(n,lin)
        if i.op=='rts' or n in self.r.ends:o|=self.retlive(n,lin)
        return o
    def retlive(self,n,lin):
        o=set()
        for c in self.ctxs[n]:
            for s in getattr(self,'tail',{}).get(c,()):
                if s!=n:o|=self.retlive(s,lin)
            for s in self.rets.get(c,()):o|=lin.get(s,set())
        return o
    PURE={'lda','ldx','ldy','tax','tay','txa','tya','clc','sec','and','ora','eor','cmp','cpx','cpy','inx','iny','dex','dey','adc','sbc'}
    def liveness(self):
        self.dead=set()
        while True:
            lin={n:set() for n in self.live};lout={n:set() for n in self.live};changed=True
            order=sorted(self.live,reverse=True)
            while changed:
                changed=False
                for n in order:
                    o=self.flow_out(n,lin)
                    if n in self.dead:new=set(o)
                    else:
                        u,d=self.effect(n);new=(o-d)|u
                    lout[n]=o
                    if new!=lin[n]:lin[n]=new;changed=True
            self.lin,self.lout=lin,lout;more=set()
            for n in self.live-self.dead:
                i=self.p.items[n]
                if i.op in self.PURE and not (i.op in('asl','lsr','rol','ror') and i.mode!='imp'):
                    u,d=self.effect(n)
                    w=set(d)
                    if i.op in('and','ora','eor','adc','sbc'):w.add('A')
                    if i.op in('inx','dex'):w.add('X')
                    if i.op in('iny','dey'):w.add('Y')
                    if not (w&lout[n]):more.add(n)
            if not more:break
            self.dead|=more
    # ---- where Y already holds the structure pointer for X
    def kind(self,i):
        if i.mode in('absx','absy') and i.op not in BRANCH:
            l,v,h=self.p.resolve(i.arg,i.bank)
            if l is None and v not in self.plain and v<0x4000:
                s=self.ram.struct(v)
                assert s,(i,hex(v));return s
        return None
    def ptr_after(self,n,s):
        i=self.p.items[n]
        if n in self.dead:return s
        if i.mode=='absx':
            k=self.kind(i)
            if k:s=k[0]
        if i.op in('ldx','tax','inx','dex'):s=None
        if n in self.call and self.stub(self.call[n]) and 'x' not in self.preserve.get(self.call[n],''):s=None
        return s
    def pointers(self):
        r=self.r;p=self.p;st={};summary={};callers={}
        nodes={(c,i.index) for c,i in r.state if i.index in self.live}
        contexts={c for c,_ in nodes}
        def meet(a,b):return b if a is None and False else (a if a==b else 0)
        work=[]
        def push(k,s):
            if k not in nodes:return
            old=st.get(k,'?');new=s if old=='?' else meet(old,s)
            if new!=old:st[k]=new;work.append(k)
        def ret(c,s):
            old=summary.get(c,'?');new=s if old=='?' else meet(old,s)
            if new!=old:
                summary[c]=new
                for k in callers.get(c,()):work.append(k)
        for c in contexts:push((c,p.labels[c].index),'ENTRY')
        for t in r.enemy_tables:
            for l in r.table(p.labels[t]):push(('exe_enemy_routine',p.labels[l].index),'E')
        while work:
            c,n=work.pop();i=p.items[n];s=self.ptr_after(n,st[(c,n)]) or 0
            if n in self.call and not self.stub(self.call[n]):
                f=self.call[n];callers.setdefault(f,set()).add((c,n))
                if f in summary:
                    q=summary[f];push((c,n+1),s if q=='ENTRY' else q)
                continue
            if i.op=='rts' or n in r.ends or (i.op=='jmp' and n in self.call):ret(c,s);continue
            for t in self.succ[n]:push((c,t),s)
        entry={c:'?' for c in contexts}
        for c in r.state:pass
        roots=contexts-set(callers)
        for c in roots:entry[c]=0
        changed=True
        while changed:
            changed=False
            for f,ks in callers.items():
                v='?'
                for c,n in ks:
                    s=self.ptr_after(n,st[(c,n)]) or 0
                    if s=='ENTRY':s=entry[c]
                    if s=='?':continue
                    v=s if v=='?' else meet(v,s)
                if v!='?' and entry[f]!=v:entry[f]=v;changed=True
        self.ptr={}
        for (c,n),s in st.items():
            if s=='ENTRY':s=entry[c]
            if s=='?':s=0
            o=self.ptr.get(n,'?');self.ptr[n]=s if o=='?' else meet(o,s)
    # ---- emission
    def e(self,t,w=1):self.out.append(('i',t,w))
    def lab(self,n):return f'.L{n}'
    def sym(self,l,off=0):
        i=self.p.labels[l];self.datalabels.add(l)
        return f'D_{self.clean(l)}'+(f'+{off}' if off>0 else f'{off}' if off<0 else '')
    @staticmethod
    def clean(l):return l.replace('@','_')
    def blocks(self):
        p=self.p;pred={}
        for n in self.live:
            for s in self.succ[n]:pred.setdefault(s,set()).add(n)
        entry={self.p.labels[l].index for l in self.call.values() if not self.stub(l)}
        entry|={self.p.labels[l].index for l in self.r.ret if l in self.p.labels}
        for tbl in self.disp.values():entry|={self.p.labels[t].index for t in tbl if t and not self.stub(t)}
        for t in self.r.enemy_tables:
            for l in self.r.table(self.p.labels[t]):entry.add(self.p.labels[l].index)
        for n in self.live:
            if p.items[n].mode=='ind':entry|=set(self.ind(p.items[n]))
        self.entry=entry;after={n+1 for n in self.call if not self.stub(self.call[n])}
        self.canon=set();self.start=set(entry)
        for n in self.live:
            ps=pred.get(n,set())
            if n in entry or n in after or len(ps)!=1 or next(iter(ps))>=n:self.canon.add(n)
            elif next(iter(ps))!=n-1 or len(self.succ[n-1])>1:pass
        self.pred=pred;self.target={s for n in self.live for s in self.succ[n] if s!=n+1}|entry
    def need(self,x,n):return x in self.lin.get(n,())
    def run(self):
        self.blocks();self.inherit={};prev=None
        for n in sorted(self.live):
            i=self.p.items[n]
            if n in self.target:self.out.append(('l',self.lab(n)))
            for l in i.labels:
                if '@' not in l:self.out.append(('c',l))
            if n in self.canon or prev!=n-1 and n not in self.inherit:
                self.c='norm';self.f=[True,None];self.z=None
            elif n in self.inherit:self.c,self.f,self.z=self.inherit[n][0],list(self.inherit[n][1]),self.inherit[n][2]
            self.y=self.ptr.get(n,0)
            j=self.joint[n][3]
            if j==1:self.c=0
            elif j==2:self.c=1
            if n not in self.dead:self.ins(n,i)
            if n in self.r.ends:
                assert i.op not in BRANCH,i
                if n in self.call:self.c='norm';self.f=[True,None];assert i.op=='jsr'
                if 'C' in self.lout[n]:self.normal()
                if 'F' in self.lout[n]:self.settle()
                self.e('ret')
            prev=n
            if n+1 in self.canon and n+1 in self.succ[n] and i.op not in BRANCH:
                self.convert(n+1)
        return self.out
    def flip(self):
        if self.f[0] and self.f[1] is None:
            self.e('in r19,0x3f');self.e('ldi r18,1');self.e('eor r19,r18');self.e('out 0x3f,r19')
        else:
            self.e('rol r0');self.e('com r0');self.e('ror r0');self.f[0]=False
        self.c={'norm':'inv','inv':'norm'}[self.c]
    def normal(self,want='norm'):
        if self.c in(0,1):
            self.e('sec' if (self.c==1)==(want=='norm') else 'clc');self.c=want
        elif self.c!=want:self.flip()
    def settle(self):
        """put N and Z into SREG"""
        if not self.f[0]:
            assert self.f[1],'lost flags';self.e(f'tst {self.f[1]}');self.f[0]=True
    def convert(self,t):
        if self.need('C',t) and self.joint[t][3]==3:self.normal()
        if self.need('F',t):self.settle()
    def keep(self,n):
        """Will code that changes SREG before instruction n's own work lose anything?"""
        i=self.p.items[n];u,d=self.effect(n)
        c=self.c in('norm','inv') and ('C' in u or ('C' in self.lout[n] and 'C' not in d))
        f=self.f[0] and 'F' in self.lout[n] and 'F' not in d and self.f[1] is None
        if not(c or f):self.f[0]=False
        return c or f
    def wrote(self,reg):
        if self.f[1]==reg:self.f[1]=None
    def pointer(self,n,i):
        """returns 'Y+off' or 'Z+off'"""
        k,f=self.kind(i)
        if i.mode=='absx':
            if self.y!=k:
                self.e(f"rcall ptr_Y_{k}{'_k' if self.keep(n) else ''}",2);self.helpers.add('ptr');self.y=k
            return f'Y+{f}'
        if self.z!=k:
            self.e(f"rcall ptr_Z_{k}{'_k' if self.keep(n) else ''}",2);self.z=k
        return f'Z+{f}'
    def operand(self,n,i,rd):
        """load the operand; returns the register that holds it"""
        l,v,h=self.p.resolve(i.arg,i.bank)
        if i.mode=='imm':
            assert rd in HIGH
            if l:
                tgt=self.p.labels[l]
                s=f'pm({self.lab(tgt.index)})' if tgt.kind=='code' else self.sym(l,v)
                self.e(f"ldi {rd},{'lo8' if h=='<' else 'hi8'}({s})")
            else:self.e(f'ldi {rd},{v&255}')
            return rd
        if i.mode=='abs' and l:
            assert not self.keep(n),i
            s=self.sym(l,v);self.e(f'ldi r30,lo8({s})');self.e(f'ldi r31,hi8({s})');self.e(f'lpm {rd},Z');self.z=None;return rd
        if i.mode=='abs':
            assert l is None,i
            if v in ZP:return ZP[v]
            self.e(f'lds {rd},{self.ram.place(v)}',2);return rd
        if i.mode=='indy':
            lo=ZP.get(v);hi=ZP.get(v+1)
            if lo and hi and int(lo[1:])%2==0 and int(hi[1:])==int(lo[1:])+1:self.e(f'movw r30,{lo}')
            else:
                for d,a in(('r30',v),('r31',v+1)):
                    if a in ZP:self.e(f'mov {d},{ZP[a]}')
                    else:self.e(f'lds {d},{self.ram.place(a)}',2)
            self.e(f"rcall lpm_y{'_k' if self.keep(n) else ''}",2);self.z=None
            if rd!='r0':self.e(f'mov {rd},r0')
            return rd
        if l or v in self.plain:
            s=self.sym(l,v) if l else self.ram.plain(v,self.plain[v])
            self.e(f'ldi r30,lo8({s})');self.e(f'ldi r31,hi8({s})');r='x' if i.mode=='absx' else 'y';self.z=None
            k='_k' if self.keep(n) else ''
            if l:
                self.e(f'rcall lpm_{r}{k}',2)
                if rd!='r0':self.e(f'mov {rd},r0')
            else:self.e(f'rcall add_{r}{k}',2);self.e(f'ld {rd},Z')
            return rd
        a=self.pointer(n,i);self.e(f'ldd {rd},{a}');return rd
    def store(self,n,i,rs):
        l,v,h=self.p.resolve(i.arg,i.bank);assert l is None,i
        if v>=0x4000:
            # sound chip register: r18=value, r19=register; every flag and register survives
            self.e(f'mov r18,{rs}')
            self.e(f'ldi r19,{v&31}')
            self.e(f"rcall sound_port{ {'abs':'','absx':'_x','absy':'_y'}[i.mode]}",2);self.z=None;return
        if i.mode=='abs':
            if v in ZP:self.e(f'mov {ZP[v]},{rs}');self.wrote(ZP[v])
            else:self.e(f'sts {self.ram.place(v)},{rs}',2)
        elif v in self.plain:
            s=self.ram.plain(v,self.plain[v]);r='x' if i.mode=='absx' else 'y';self.z=None
            self.e(f'ldi r30,lo8({s})');self.e(f'ldi r31,hi8({s})');self.e(f"rcall add_{r}{'_k' if self.keep(n) else ''}",2);self.e(f'st Z,{rs}')
        else:self.e(f'std {self.pointer(n,i)},{rs}')
    def ins(self,n,i):
        op=i.op;out=self.lout[n]
        reg={'a':RA,'x':RX,'y':RY}
        if op in BRANCH:return self.branch(n,i)
        if n in self.disp:
            assert not ({'C','F'}&out),i
            t=f'T_{n}';self.e(f'ldi r30,lo8({t})');self.e(f'ldi r31,hi8({t})');self.e('rjmp dispatch_a',2)
            self.out.append(('table',t,self.disp[n]));return
        if i.mode=='ind':
            v=self.p.resolve(i.arg,i.bank)[1]
            if 'C' in out:self.normal()
            if 'F' in out:self.settle()
            self.e(f'movw r30,{ZP[v]}');self.e('ijmp');return
        if op in('jsr','jmp'):
            if n in self.call:
                l=self.call[n];t=self.p.labels[l].index
                if l in self.noop:
                    if op=='jmp':
                        if 'C' in out:self.normal()
                        if 'F' in out:self.settle()
                        self.e('ret')
                    return
                if l in self.r.zeros:
                    if 'A' in out or 'F' in out:self.e(f'mov {RA},r1')
                    self.c=0;self.f=[False,RA];self.z=None
                    if op=='jmp':
                        if 'C' in out:self.normal()
                        if 'F' in out:self.settle()
                        self.e('ret')
                    return
                if self.stub(l):
                    self.e(f"{'rcall' if op=='jsr' else 'rjmp'} N_{l}",2)
                    keep=self.preserve.get(l,'')
                    self.f=[True,None];self.c='norm';self.z=None
                    if 'x' not in keep:self.y=0
                    return
                self.convert(t);self.e(f'rcall {self.lab(t)}',2);self.c='norm';self.f=[True,None];self.z=None;return
            t=self.succ[n][0]
            if t in self.canon:self.convert(t)
            else:self.inherit[t]=(self.c,list(self.f),None)
            nxt=[m for m in (n+1,) if m==t]
            if not nxt:self.out.append(('j',self.lab(t)))
            return
        if op=='rts':
            if 'C' in out:self.normal()
            if 'F' in out:self.settle()
            self.e('ret');return
        if op in('lda','ldx','ldy'):
            rd=reg[op[2]];s=self.operand(n,i,rd)
            if s!=rd:self.e(f'mov {rd},{s}')
            self.f=[False,rd]
            if op=='ldx':self.y=0
            if op=='ldy':self.z=None
        elif op in('sta','stx','sty'):
            self.store(n,i,'r1' if self.zero(n) else reg[op[2]])
        elif op in('tax','tay','txa','tya'):
            self.e(f'mov {reg[op[2]]},{reg[op[1]]}');self.f=[False,reg[op[2]]]
            if op=='tax':self.y=0
            if op=='tay':self.z=None
        elif op in('inx','iny','dex','dey'):
            r=reg[op[2]];self.e(f'{op[:2]}{"c"} {r}');self.f=[True,r]
            if op[2]=='x':self.y=0
            else:self.z=None
        elif op in('inc','dec'):
            s=self.operand(n,i,'r18');self.e(f'{op} {s}')
            if s=='r18':self.store(n,i,'r18')
            self.f=[True,s]
        elif op in('and','ora','eor'):
            name={'and':'and','ora':'or','eor':'eor'}[op];l,v,h=self.p.resolve(i.arg,i.bank)
            if i.mode=='imm' and op!='eor':self.e(f'{name}i {RA},{v&255}')
            elif i.mode=='imm' and v&255==255:self.keep_c_com(n)
            else:s=self.operand(n,i,'r18');self.e(f'{name} {RA},{s}')
            self.f=[True,RA]
        elif op=='adc':
            l,v,h=self.p.resolve(i.arg,i.bank);live='C' in out
            if i.mode=='imm' and self.c in(0,1) and not live and l is None:
                k=(v+self.c)&255
                if k:self.e(f'subi {RA},{(-k)&255}');self.f=[True,RA]
                else:self.f=[False,RA]
            else:
                s=self.operand(n,i,'r18')
                if self.c==0:self.e(f'add {RA},{s}')
                else:self.normal();self.e(f'adc {RA},{s}')
                self.f=[True,RA]
            self.c='norm'
        elif op=='sbc':
            l,v,h=self.p.resolve(i.arg,i.bank);live='C' in out
            if i.mode=='imm' and l is None and (self.c==1 or self.c==0 and not live):
                self.e(f'subi {RA},{(v+1-self.c)&255}');self.f=[True,RA]
            elif i.mode=='imm' and l is None:
                self.normal('inv');self.e(f'sbci {RA},{v&255}');self.f=[False,RA]
            else:
                s=self.operand(n,i,'r18')
                if self.c==1:self.e(f'sub {RA},{s}');self.f=[True,RA]
                else:self.normal('inv');self.e(f'sbc {RA},{s}');self.f=[False,RA]
            self.c='inv'
        elif op in('cmp','cpx','cpy'):
            r={'cmp':RA,'cpx':RX,'cpy':RY}[op];l,v,h=self.p.resolve(i.arg,i.bank)
            if i.mode=='imm' and l is None and v&255==0:self.c=1;self.f=[False,r];return
            if i.mode=='imm' and l is None:self.e(f'cpi {r},{v&255}')
            else:s=self.operand(n,i,'r18');self.e(f'cp {r},{s}')
            self.c='inv';self.f=[True,None]
        elif op in('asl','lsr','rol','ror'):
            if op in('rol','ror'):
                if self.c in(0,1):pass
                else:self.normal()
            if i.mode=='imp':s=RA
            else:s=self.operand(n,i,'r18')
            if op in('rol','ror'):self.normal()
            self.e(f"{'lsl' if op=='asl' else op} {s}");self.c='norm'
            if s=='r18':self.store_keep(n,i)
            self.f=[True,s]
        elif op in('clc','sec'):self.c=int(op=='sec')
        elif op=='pha':self.e(f'push {RA}')
        elif op=='pla':self.e(f'pop {RA}');self.f=[False,RA]
        elif op=='php':
            self.normal();self.settle();self.e('in r18,0x3f');self.e('push r18')
        elif op=='plp':self.e('pop r18');self.e('andi r18,0x7f');self.e('bld r18,7') if False else self.e('in r19,0x3f');self.e('bst r19,7');self.e('bld r18,7');self.e('out 0x3f,r18');self.c='norm';self.f=[True,None]
        else:raise Exception(i)
    def keep_c_com(self,n):self.e('ldi r18,255');self.e(f'eor {RA},r18')
    def store_keep(self,n,i):
        # the pointer is already valid from the load, so no flag is touched
        l,v,h=self.p.resolve(i.arg,i.bank)
        assert i.mode=='abs' or self.kind(i),i
        before=len(self.out);self.store(n,i,'r18');assert len(self.out)==before+1
    def branch(self,n,i):
        flag,want=BRANCH[i.op];taken=self.r.taken[n];t=self.p.labels[self.r.target(i)].index
        if len(taken)==1:
            if True in taken:
                if t in self.canon:self.convert(t)
                else:self.inherit[t]=(self.c,list(self.f),None)
                self.out.append(('j',self.lab(t)))
            elif n+1 in self.canon and i.nxt.kind=='code':self.convert(n+1)
            return
        if flag=='C':
            c=self.c
            if c in(0,1):raise Exception(('constant carry',i))
            cond={('norm',0):'brcc',('norm',1):'brcs',('inv',0):'brcs',('inv',1):'brcc'}[(c,want)]
            tc,nc=want,1-want
        else:
            self.settle();cond={('Z',1):'breq',('Z',0):'brne',('N',1):'brmi',('N',0):'brpl'}[(flag,want)];tc=nc=self.c
        opposite={'brcc':'brcs','brcs':'brcc','breq':'brne','brne':'breq','brmi':'brpl','brpl':'brmi'}
        save=(self.c,list(self.f),self.z)
        self.c=tc
        mark=len(self.out)
        if t in self.canon:self.convert(t)
        else:self.inherit[t]=(tc,list(self.f),None)
        extra=self.out[mark:];del self.out[mark:]
        if extra:
            skip=f'.Ls{n}';self.out.append(('b',opposite[cond],cond,skip));self.out+=extra;self.out.append(('j',self.lab(t)));self.out.append(('l',skip))
        else:self.out.append(('b',cond,opposite[cond],self.lab(t)))
        self.c,self.f,self.z=nc,list(save[1]),save[2]
        if n+1 in self.canon and i.nxt.kind=='code':self.convert(n+1)
        else:self.inherit[n+1]=(self.c,list(self.f),self.z)
    # ---- text
    def relax(self):
        out=[];drop=set()
        for k,o in enumerate(self.out):   # jump to the next instruction
            if o[0]=='j':
                m=k+1
                while m<len(self.out) and self.out[m][0] in 'lc':
                    if self.out[m][0]=='l' and self.out[m][1]==o[1]:drop.add(k)
                    m+=1
        items=[o for k,o in enumerate(self.out) if k not in drop]
        long=set();longj=set()
        while True:
            pos=0;at={};where=[]
            for k,o in enumerate(items):
                where.append(pos)
                if o[0]=='l':at[o[1]]=pos
                elif o[0]=='i':pos+=o[2]
                elif o[0]=='b':pos+=1 if k not in long else (2 if k not in longj else 3)
                elif o[0]=='j':pos+=2 if k in longj else 1
            more=False
            for k,o in enumerate(items):
                if o[0]=='b':
                    d=at[o[3]]-where[k]-1
                    if not -60<=d<=60 and k not in long:long.add(k);more=True
                    if k in long and abs(d)>1990 and k not in longj:longj.add(k);more=True
                elif o[0]=='j' and abs(at[o[1]]-where[k])>1990 and k not in longj:longj.add(k);more=True
            if not more:break
        text=[]
        for k,o in enumerate(items):
            if o[0]=='l':text.append(o[1]+':')
            elif o[0]=='c':text.append('F_'+o[1]+':')
            elif o[0]=='i':text.append('\t'+(o[1].replace('rcall','call').replace('rjmp','jmp') if o[2]==2 else o[1]))
            elif o[0]=='j':text.append(f"\t{'jmp' if k in longj else 'rjmp'} {o[1]}")
            elif o[0]=='b':
                if k not in long:text.append(f'\t{o[1]} {o[3]}')
                else:text+=[f'\t{o[2]} .Lo{k}',f"\t{'jmp' if k in longj else 'rjmp'} {o[3]}",f'.Lo{k}:']
        self.words=pos
        return text
    def tables(self):
        t=[]
        for o in self.out:
            if o[0]=='table':
                t.append(f'{o[1]}:')
                for l in o[2]:
                    if l is None:t.append('\t.word 0')
                    elif self.stub(l):t.append(f'\t.word pm(N_{l})')
                    else:t.append(f'\t.word pm({self.lab(self.p.labels[l].index)})')
        return t
    def falls(self,i,out):
        """does a sound go on past the end of this item?"""
        if not self.streams or i.index not in out:return False
        if not any(l.startswith('sound_') for l in self.p.items[i.index+1].labels):return False
        row=out[i.index];end=lambda r:[x for q,x in r if q=='b'][-1:]
        if i.op=='.addr':
            b=out.get(i.index-1,[]);return [x for _,x in b][-2:]!=['254','255']
        return end(row)!=['255']
    def data(self,known):
        """known: label -> mask of elements used, or nothing"""
        p=self.p;done=set();out={};todo=[l for l in self.datalabels]
        while todo:
            l=todo.pop();i=p.labels[l]
            if i.kind=='code' or i.index in out:continue
            first=True
            while i is not None and i.kind=='data' and (first or not i.labels or self.falls(p.items[i.index-1],out)) and i.index not in out:
                first=False;row=[]
                if i.op=='.incbin':
                    out[i.index]=[('b',str(v)) for v in incbin(i.arg[0])];i=i.nxt;continue
                for a in i.arg:
                    m,v,h=p.resolve(a,i.bank)
                    if i.op=='.addr':
                        if m in self.unused:row.append(('w','0'));continue
                        if m is None:row.append(('w',str(v)));continue
                        t=p.labels[m]
                        if t.kind=='code':
                            row.append(('w',f'pm({self.lab(t.index)})' if t.index in self.target and t.index in self.live else '0'))
                        else:
                            todo.append(m);row.append(('w',f'D_{self.clean(m)}+{v}'))
                    elif m:todo.append(m);row.append(('b',f"{'lo8' if h=='<' else 'hi8'}(D_{self.clean(m)}+{v})"))
                    else:row.append(('b',str(v&255)))
                out[i.index]=row;i=i.nxt
        t=[];n=0
        for k in sorted(out):
            for l in p.items[k].labels:t.append(f'D_{self.clean(l)}:')
            row=out[k]
            for w in 'wb':
                r=[x for q,x in row if q==w]
                if r:t.append(('\t.word ' if w=='w' else '\t.byte ')+','.join(r));n+=len(r)*(2 if w=='w' else 1)
        self.databytes=n
        return t
