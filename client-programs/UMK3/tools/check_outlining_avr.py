"""Compare every outlined site with the compiler's unmodified instructions.

This is a fragment equivalence test under synthetic machine contexts, not a
whole-game, interrupt, or timing proof. The reference is separately linked
from unchanged compiler assembly with labels added only for correspondence.
"""
import argparse,hashlib,json,random,re
from pathlib import Path
from check_refill_avr import CPU as Base
import audio_avr_model as avr

class InvalidContext(Exception):pass
class CPU(Base):
    def before_step(self):
        if self.pc in self.code:
            _,op,arg,_=self.code[self.pc]
            if op=='ret' and self.calls:
                at=self.sp();word=self.mem[at+1]<<8|self.mem[at+2]
                assert word*2==self.calls[-1],('Changed hardware return address',self.pc,word*2,self.calls[-1])
        stop=super().before_step()
        if stop:return True
        _,op,arg,_=self.code[self.pc];a=[s.strip() for s in arg.split(',')]
        if op in ('ld','ldd','st','std','lds','sts'):
            ref=a[1] if op.startswith('ld') else a[0]
            if op in ('lds','sts'):address=int(ref,0)
            else:
                index={'X':26,'Y':28,'Z':30}[ref.lstrip('-')[0]];address=self.word(index)
                if ref.startswith('-'):address=(address-1)&65535
                if '+' in ref and ref.split('+')[1]:address=(address+int(ref.split('+')[1]))&65535
            if not 256<=address<=4351 or address in self.scratch:raise InvalidContext((op,address))
        return False

def symbols(path):
    return {v[-1]:(int(v[0],16),int(v[1],16) if len(v)==4 else 0) for line in (path/'MK.sym').read_text().splitlines() if len(v:=line.split()) in (3,4)}
class Program:
    def __init__(self,path):
        self.path=path;self.s=symbols(path);avr.artifact=lambda profile,suffix:path/('MK'+suffix)
        self.c=CPU('outlined-fragment');self.c.breakpoints=set()
        self.c.flash[:65536]=bytes((n*73^(n>>8))&255 for n in range(65536))
    def setup(self,seed):
        c=self.c;r=random.Random(seed);mode=seed%4
        c.r[:]=list(r.randbytes(32));c.mem[:]=bytes(len(c.mem))
        c.mem[256:4352]=r.randbytes(4096) if mode&1 else bytes([0,4])*2048
        if mode<2:
            for n in range(0,32,2):c.r[n]=r.randrange(2);c.r[n+1]=0
            if mode==0:
                for n,at in ((26,0x300),(28,0x500),(30,0x700)):c.r[n:n+2]=at.to_bytes(2,'little')
        elif mode==2:
            for n in range(0,32,2):c.r[n:n+2]=(0x300+16*r.randrange(128)).to_bytes(2,'little')
        c.c=seed&1;c.z=seed>>1&1;c.n=seed>>2&1;c.s=seed>>3&1;c.t=seed>>4&1
        c.calls=[];c.stack=[];c.cycles=0;c.setsp(0x1040);c.scratch={0x103f,0x1040}
    def state(self,ignore_scratch):
        c=self.c;memory=bytearray(c.mem[256:4352])
        if ignore_scratch:
            for at in c.scratch:memory[at-256]=0
        return bytes(c.r),(c.c,c.z,c.n,c.s,c.t),bytes(memory),c.sp(),tuple(c.calls)

def main():
    p=argparse.ArgumentParser();p.add_argument('--artifacts',type=Path,required=True);p.add_argument('--contexts',type=int,default=16);p.add_argument('--report',type=Path,required=True);a=p.parse_args();out=a.artifacts.resolve()
    info=json.loads((out/'outlining.json').read_text());old=Program(out/'unoutlined');new=Program(out)
    old_ram={n:v for n,v in old.s.items() if v[0]>=0x800000};new_ram={n:v for n,v in new.s.items() if v[0]>=0x800000}
    assert old_ram==new_ram,('SRAM layout changed',[(n,v,new_ram.get(n)) for n,v in old_ram.items() if new_ram.get(n)!=v])
    groups={g['name']:g for g in info['groups']};tail_relaxed=0;cases=0;excluded=0;costs=[];trace=hashlib.sha256()
    feedback=json.loads((out/'restored-sites.json').read_text()) if (out/'restored-sites.json').exists() else None
    restored={r['label'] for r in feedback['restored_sites']} if feedback else set()
    if feedback:assert feedback['elf_after_sha256']==hashlib.sha256((out/'MK.elf').read_bytes()).hexdigest()
    for number,site in enumerate(info['sites']):
        label=site['label'];g=groups[site['helper']];start=old.s[label][0];end=old.s[label+'_end'][0];new_start=new.s[label][0];new_end=new.s[label+'_end'][0];helper=new.s[site['helper']][0]
        original=sorted(at for at in old.c.code if start<=at<end);assert len(original)==site['instruction_count'],(label,'original count',original)
        n=helper;helper_code=[]
        for _ in range(len(g['instructions'])+(0 if g['tail'] else 1)):
            helper_code.append(n);n+=new.c.code[n][0]
        # Every moved non-control instruction must be byte-identical to
        # the independently linked compiler reference, not merely agree
        # on the sampled contexts. SRAM addresses were checked above.
        old_prefix_end=original[-1] if site['tail'] else end
        helper_prefix_end=helper_code[-1]
        old_prefix=(out/'unoutlined/MK.bin').read_bytes()[start:old_prefix_end]
        new_prefix=(out/'MK.bin').read_bytes()[helper:helper_prefix_end]
        assert old_prefix==new_prefix,(label,'moved instruction bytes differ')
        op=new.c.code[new_start][1]
        if label in restored:
            old_bytes=(out/'unoutlined/MK.bin').read_bytes()[start:end]
            new_bytes=(out/'MK.bin').read_bytes()[new_start:new_end]
            assert len(old_bytes)==4 and old_bytes==new_bytes,(label,'restored compiler bytes differ')
            old_stop=end;new_stop=new_end;pushed=False
        elif site['tail']:
            assert new.c.code[new_start][3]==helper,(label,'wrong helper target')
            assert op in ('jmp','rjmp');old_stop=original[-1];new_stop=helper_code[-1]
            control_old=old.c.code[old_stop];control_new=new.c.code[new_stop]
            assert (control_old[1]=='ret')==(control_new[1]=='ret')
            if control_old[1]!='ret':
                assert control_old[1] in ('jmp','rjmp') and control_new[1] in ('jmp','rjmp')
                target=g['instructions'][-1].split(' ',1)[1];name=re.match(r'[\w.]+',target)[0]
                assert control_old[3]-old.s[name][0]==control_new[3]-new.s[name][0],(label,'tail target changed')
            pushed=False
        elif op in ('jmp','rjmp'):
            assert new.c.code[new_start][3]==helper,(label,'wrong helper target')
            # AVR ld can turn CALL+RET into a tail jump to our RET-ending
            # helper. Compare at those RETs, before either returns.
            assert old.c.code[end][1]=='ret' and new.c.code[helper_code[-1]][1]=='ret'
            old_stop=end;new_stop=helper_code[-1];pushed=False;tail_relaxed+=1
        else:
            assert op in ('call','rcall') and new.c.code[new_start][3]==helper and new.c.code[helper_code[-1]][1]=='ret'
            old_stop=end;new_stop=new_end;pushed=True
        accepted=0
        for attempt in range(a.contexts*256):
            seed=number*65537+attempt
            old.setup(seed);new.setup(seed)
            try:old.c.run(start,old_stop);new.c.run(new_start,new_stop)
            except InvalidContext:excluded+=1;continue
            assert old.state(pushed)==new.state(pushed),(label,seed,'register/flags/SRAM/SP/call state differs')
            delta=new.c.cycles-old.c.cycles;costs.append(delta);trace.update(bytes(old.c.r));cases+=1;accepted+=1
            if accepted==a.contexts:break
        assert accepted==a.contexts,(label,'insufficient valid synthetic contexts',accepted)
        if (number+1)%100==0:print('Outlined sites compared:',number+1,flush=True)
    r=dict(passed=True,experimental=True,production_ready=False,linked_program_sha256=hashlib.sha256((out/'MK.bin').read_bytes()).hexdigest(),unoutlined_program_sha256=hashlib.sha256((out/'unoutlined/MK.bin').read_bytes()).hexdigest(),groups=len(groups),sites=len(info['sites']),contexts_per_site=a.contexts,cases=cases,tail_relaxed_sites=tail_relaxed,restored_direct_sites=len(restored),excluded_invalid_pointer_contexts=excluded,extra_cycles_min=min(costs),extra_cycles_max=max(costs),same_sram_layout=True,byte_identical_noncontrol_sites=len(info['sites']),hardware_return_addresses_checked=True,trace_sha256=trace.hexdigest(),checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),outliner_report_sha256=hashlib.sha256((out/'outlining.json').read_bytes()).hexdigest(),scope='Every linked selected site versus unchanged compiler instructions, synthetic SRAM/flash and valid physical SRAM pointers; exact registers, modeled flags, live memory, SP and call state. Unused two-byte CALL scratch excluded from body comparisons; pointer contexts aliasing it or outside SRAM explicitly excluded. Tail control targets and linker tail relaxation checked. No IRQ, whole-game or performance proof.')
    a.report.write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
if __name__=='__main__':main()
