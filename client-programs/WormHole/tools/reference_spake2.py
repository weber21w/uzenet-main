#!/usr/bin/env python3
"""Small dependency-free reference for the exact SPAKE2_Symmetric profile
used by Magic Wormhole's current Python implementation.

This is deliberately a clarity/test-vector implementation, not production
constant-time crypto. The AVR implementation must not copy Python big-int code.
"""
from __future__ import annotations
import hashlib, hmac
from dataclasses import dataclass

Q = 2**255 - 19
L = 2**252 + 27742317777372353535851937790883648493
D = (-121665 * pow(121666, Q-2, Q)) % Q
I = pow(2, (Q-1)//4, Q)
IDENTITY = (0, 1, 1, 0)
APPID_FILE = b"lothar.com/wormhole/text-or-file-xfer"
SIDE = b"S"

def hkdf_sha256(ikm: bytes, length: int, salt: bytes=b"", info: bytes=b"") -> bytes:
    prk = hmac.new(salt, ikm, hashlib.sha256).digest()
    t = b""; out = b""; c = 1
    while len(out) < length:
        t = hmac.new(prk, t + info + bytes([c]), hashlib.sha256).digest()
        out += t; c += 1
    return out[:length]

def xrecover(y: int) -> int:
    xx = (y*y - 1) * pow((D*y*y + 1) % Q, Q-2, Q) % Q
    x = pow(xx, (Q+3)//8, Q)
    if (x*x - xx) % Q: x = x * I % Q
    if x & 1: x = Q-x
    return x

BY = 4 * pow(5, Q-2, Q) % Q
BX = xrecover(BY)
BASE = (BX, BY, 1, BX*BY % Q)

def add(p, q):
    X1,Y1,Z1,T1=p; X2,Y2,Z2,T2=q
    A=(Y1-X1)*(Y2-X2)%Q; B=(Y1+X1)*(Y2+X2)%Q
    C=T1*(2*D)*T2%Q; DD=Z1*2*Z2%Q
    E=(B-A)%Q; F=(DD-C)%Q; G=(DD+C)%Q; H=(B+A)%Q
    return (E*F%Q,G*H%Q,F*G%Q,E*H%Q)

def double(p):
    X,Y,Z,T=p
    A=X*X%Q; B=Y*Y%Q; C=2*Z*Z%Q; DD=(-A)%Q
    E=((X+Y)*(X+Y)-A-B)%Q; G=(DD+B)%Q; F=(G-C)%Q; H=(DD-B)%Q
    return (E*F%Q,G*H%Q,F*G%Q,E*H%Q)

def scalarmult(p, n: int):
    n %= L
    r=IDENTITY
    while n:
        if n & 1: r=add(r,p)
        p=double(p); n >>= 1
    return r

def scalarmult_unreduced(p, n: int):
    r=IDENTITY
    while n:
        if n & 1: r=add(r,p)
        p=double(p); n >>= 1
    return r

def affine(p):
    X,Y,Z,T=p; zi=pow(Z,Q-2,Q)
    return X*zi%Q,Y*zi%Q

def encodepoint(p) -> bytes:
    x,y=affine(p); v=y | ((x&1)<<255)
    return v.to_bytes(32,"little")

def isoncurve_xy(x,y):
    return (-x*x+y*y-1-D*x*x*y*y)%Q == 0

def decodepoint(b: bytes):
    if len(b)!=32: raise ValueError("point length")
    v=int.from_bytes(b,"little"); y=v & ((1<<255)-1)
    x=xrecover(y)
    if bool(x&1)!=bool(v&(1<<255)): x=Q-x
    if not isoncurve_xy(x,y): raise ValueError("not on curve")
    p=(x%Q,y%Q,1,x*y%Q)
    if encodepoint(p)==b"\x01"+b"\x00"*31: raise ValueError("identity")
    if affine(scalarmult_unreduced(p,L)) != (0,1): raise ValueError("wrong subgroup")
    return p

def arbitrary_element(seed: bytes):
    hseed=hkdf_sha256(seed,48,info=b"SPAKE2 arbitrary element")
    y=int.from_bytes(hseed,"big")%Q
    plus=0
    while True:
        yp=(y+plus)%Q; x=xrecover(yp)
        if isoncurve_xy(x,yp):
            p=(x,yp,1,x*yp%Q)
            p8=scalarmult_unreduced(p,8)
            if affine(p8)!=(0,1) and affine(scalarmult_unreduced(p8,L))==(0,1): return p8
        plus += 1

S = arbitrary_element(b"symmetric")

def password_to_scalar(password: bytes):
    return int.from_bytes(hkdf_sha256(password,48,info=b"SPAKE2 pw"),"big") % L

def random_scalar(entropy64: bytes):
    if len(entropy64)!=64: raise ValueError("python-spake2 Ed25519 requests exactly 64 entropy bytes")
    return int.from_bytes(entropy64,"big") % L

@dataclass
class SymmetricPeer:
    password: bytes
    identity: bytes
    entropy64: bytes
    x: int = 0
    outbound_point: bytes = b""
    def start(self) -> bytes:
        self.x=random_scalar(self.entropy64)
        w=password_to_scalar(self.password)
        m=add(scalarmult(BASE,self.x),scalarmult(S,w))
        self.outbound_point=encodepoint(m)
        return SIDE+self.outbound_point
    def finish(self, inbound: bytes) -> bytes:
        if len(inbound)!=33 or inbound[:1]!=SIDE: raise ValueError("wrong SPAKE2 side/message")
        peer_bytes=inbound[1:]
        if peer_bytes==self.outbound_point: raise ValueError("reflection")
        peer=decodepoint(peer_bytes); w=password_to_scalar(self.password)
        unblinded=add(peer,scalarmult(S,-w))
        kbytes=encodepoint(scalarmult(unblinded,self.x))
        first,second=sorted([self.outbound_point,peer_bytes])
        transcript=(hashlib.sha256(self.password).digest()+hashlib.sha256(self.identity).digest()+first+second+kbytes)
        return hashlib.sha256(transcript).digest()

def demo_vector():
    code=b"123-purple-sausage"
    ea=bytes(range(64)); eb=bytes(reversed(range(64)))
    a=SymmetricPeer(code,APPID_FILE,ea); b=SymmetricPeer(code,APPID_FILE,eb)
    ma=a.start(); mb=b.start(); ka=a.finish(mb); kb=b.finish(ma)
    assert ka==kb
    return {"code":code.decode(),"appid":APPID_FILE.decode(),"S":encodepoint(S).hex(),"entropy_a":ea.hex(),"entropy_b":eb.hex(),"msg_a":ma.hex(),"msg_b":mb.hex(),"key":ka.hex()}

if __name__=="__main__":
    import json
    print(json.dumps(demo_vector(),indent=2,sort_keys=True))
