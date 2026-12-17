#!/usr/bin/env python3
"""Work-in-progress original-equation evaluator using the ROM-checked C FAC."""
import ctypes as C,json,subprocess,tempfile
from pathlib import Path
from applesoft_float import encode,decode
from verify_oregon_float import FP,T,ROOT

def main():
 data=json.loads((ROOT/'tests/fixtures/daily_original.json').read_text())['vectors']
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'fp.so';subprocess.run(['cc','-shared','-fPIC',str(ROOT/'oregon_float.c'),'-o',str(so)],check=True);lib=C.CDLL(str(so))
  for name in ['Load','Store','Add','Subtract','Multiply','Divide']:getattr(lib,'OregonFloat'+name).argtypes=[C.POINTER(FP),C.POINTER(C.c_uint8)]
  def op(name,a,b):
   v=FP();out=T();lib.OregonFloatLoad(C.byref(v),T.from_buffer_copy(encode(a)))
   getattr(lib,'OregonFloat'+name)(C.byref(v),T.from_buffer_copy(encode(b)))
   lib.OregonFloatStore(C.byref(v),out);return decode(bytes(out))
  add=lambda a,b:op('Add',a,b);sub=lambda a,b:op('Subtract',a,b);mul=lambda a,b:op('Multiply',a,b);div=lambda a,b:op('Divide',a,b)
  failures=[]
  for v in data:
   before=v['before']['scalars'];weather=v['weather']['scalars'];end=v['after']['scalars'];conditions=v['before']['arrays']['H1']
   s=dict(before);s.update({k:weather[k] for k in ['TM','W','PP','TR','TS']})
   ill=sum(x>0 for x in conditions)
   cold=max(0,sub(5-2*s['TM'],s['OP']));heat=s['TM']-3 if s['TM']>=3 else 2-s['TM']
   fatigue=add(s['FS'],.8) if cold>.5 or s['PF']==0 else mul(s['FS'],.5)
   strain=int(s['W']>5)+int(s['W']>7)+2*s['P']
   health=mul(.9,s['H'])
   for term in [heat,cold,8 if s['PF']==0 else s['F0'],strain,fatigue,ill,s['HR']]:health=add(health,term)
   rain=add(mul(.9,s['AR']),s['TR']);snow=add(mul(.97,s['AS']),s['TS'])
   if snow and (s['TM']>2 or s['W']==8):rain=add(rain,.5);snow=max(0,sub(snow,5))
   factor=max(0,sub(1,div(snow,40)))
   speed=mul(mul(mul(s['BS'],sub(1,mul(.1,ill))),int(not s['SD'])),factor)
   if mul(1.1,speed)>s['D']:speed=s['D']
   actual={'H':min(139,health),'FS':fatigue,'AR':rain,'AS':snow,'M':add(s['M'],speed),'D':sub(s['D'],speed),'PF':max(0,s['PF']-s['FC'])}
   for k,n in actual.items():
    if n!=end[k]:failures.append((v['day'],k,n,end[k],encode(n).hex(),encode(end[k]).hex()))
  print('Exact daily differences',len(failures),'of',len(data)*7)
  for x in failures[:24]:print(x)
if __name__=='__main__':main()
