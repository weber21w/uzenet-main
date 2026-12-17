"""Stored Applesoft numeric codec; Python doubles exactly hold its 32-bit significand."""
import math

def encode(value):
 if not value:return bytes(5)
 negative=value<0;m,e=math.frexp(abs(value));significand=int(m*(1<<32)+0.5)
 if significand==(1<<32):significand>>=1;e+=1
 exponent=e+128
 if exponent<=0:return bytes(5)
 if exponent>255:raise OverflowError(value)
 bits=(significand&0x7fffffff)|(0x80000000 if negative else 0)
 return bytes((exponent,))+bits.to_bytes(4,'big')

def decode(raw):
 if not raw[0]:return 0.0
 bits=int.from_bytes(raw[1:],'big');m=(bits&0x7fffffff)|0x80000000
 return (-1 if bits&0x80000000 else 1)*math.ldexp(m,raw[0]-160)
