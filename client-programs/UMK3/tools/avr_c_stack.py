"""Unified ATmega644 C stack and N-flag branches for the inherited AVR model.

Reference: Microchip AVR Instruction Set Manual, PUSH/POP/CALL/RCALL/RET,
BRMI/BRPL. Keep locals, saved registers and return addresses in the same SRAM.
"""
class CStack:
    def run(self,start,stop):
        self.model_stop=stop
        return super().run(start,stop)
    def sp(self):return int.from_bytes(self.mem[0x5d:0x5f],'little')
    def setsp(self,v):self.mem[0x5d:0x5f]=(v&65535).to_bytes(2,'little')
    def push(self,v):a=self.sp();self.mem[a]=v;self.setsp(a-1)
    def pop(self):a=self.sp()+1;self.setsp(a);return self.mem[a]
    def before_step(self):
        while True:
            if self.pc==self.model_stop or self.pc in getattr(self,'breakpoints',()):return True
            size,op,arg,target=self.code[self.pc];nextpc=self.pc+size
            if op=='push':self.push(self.r[int(arg[1:])]);self.pc=nextpc;self.cycles+=2
            elif op=='pop':self.r[int(arg[1:])]=self.pop();self.pc=nextpc;self.cycles+=2
            elif op in ('call','rcall'):
                self.push((nextpc//2)&255);self.push((nextpc//2)>>8)
                if target!=nextpc:self.calls.append(nextpc)
                self.pc=target;self.cycles+=4 if op=='call' else 3
            elif op=='ret':
                if not self.calls:return True
                self.pop();self.pop();self.pc=self.calls.pop();self.cycles+=4
            elif op in ('brmi','brpl'):
                take=getattr(self,'n',0)==(op=='brmi');self.pc=target if take else nextpc;self.cycles+=2 if take else 1
            else:
                a=[s.strip() for s in arg.split(',')];reg=lambda s:self.r[int(s[1:])]
                if op in ('add','adc','sub','sbc','cp','cpc','cpi','subi','sbci'):
                    lhs=reg(a[0]);rhs=int(a[1],0) if op in ('cpi','subi','sbci') else reg(a[1])
                    carry=self.c if op in ('adc','sbc','cpc','sbci') else 0
                    result=lhs+rhs+carry if op in ('add','adc') else lhs-rhs-carry
                    self.n=(result>>7)&1
                elif op in ('inc','dec'):
                    result=(reg(a[0])+(1 if op=='inc' else -1))&255
                    self.n=result>>7
                    self.s=self.n^(result==(128 if op=='inc' else 127))
                elif op in ('eor','and','andi','or','ori'):
                    lhs=reg(a[0]);rhs=int(a[1],0) if op in ('andi','ori') else reg(a[1])
                    result=lhs^rhs if op=='eor' else lhs|rhs if op in ('or','ori') else lhs&rhs
                    self.n=self.s=result>>7
                elif op in ('com','neg'):
                    result=(~reg(a[0]) if op=='com' else -reg(a[0]))&255
                    self.n=result>>7;self.s=self.n^int(op=='neg' and result==128)
                elif op in ('lsr','ror','asr'):
                    value=reg(a[0]);result=(value>>1)|((self.c<<7) if op=='ror' else value&128 if op=='asr' else 0)
                    self.n=result>>7
                elif op in ('adiw','sbiw'):
                    old=self.word(int(a[0][1:]));value=old+(1 if op=='adiw' else -1)*int(a[1],0)
                    self.n=(value>>15)&1
                    overflow=((~old&value) if op=='adiw' else (old&~value))>>15&1
                    self.s=self.n^overflow
                elif op=='mul':
                    value=reg(a[0])*reg(a[1]);self.c=(value>>15)&1;self.z=int(value==0)
                return False
