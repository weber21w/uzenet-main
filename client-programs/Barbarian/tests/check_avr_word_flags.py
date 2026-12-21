"""Check ADIW/SBIW flags used by the linked-instruction verifier."""
from sfa_avr_model import AVR
cpu=AVR.__new__(AVR);cpu.r=[0]*32;cpu.calls=[];cpu.stack=[];count=0
for op,delta in [('adiw',1),('sbiw',-1)]:
 for immediate in [0,1,2,15,31,32,62,63]:
  cpu.code={0:(2,op,f'r24,{immediate}',None),2:(2,'ret','',None)}
  for lhs in range(65536):
   cpu.setword(24,lhs);cpu.c=cpu.z=cpu.n=cpu.s=1;cpu.cycles=0;cpu.run(0,-1)
   unsigned=lhs+delta*immediate;signed=(lhs if lhs<32768 else lhs-65536)+delta*immediate
   result=unsigned&65535
   assert cpu.word(24)==result
   assert (cpu.c,cpu.z,cpu.n,cpu.s)==(int(not 0<=unsigned<=65535),int(result==0),(result>>15)&1,int(signed<0)),(op,lhs,immediate)
   assert cpu.cycles==2
   count+=1
print(f'PASS: {count} AVR word-arithmetic result/C/Z/N/S cases, every operand and boundary immediates')
