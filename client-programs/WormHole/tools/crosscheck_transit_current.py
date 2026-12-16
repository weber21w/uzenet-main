#!/usr/bin/env python3
from __future__ import annotations
import ctypes, hashlib, hmac, os, pathlib, subprocess, tempfile

ROOT=pathlib.Path(__file__).resolve().parents[1]
SRC=ROOT

class Transit(ctypes.Structure):
    _fields_=[('transit_key',ctypes.c_uint8*32),('send_key',ctypes.c_uint8*32),('receive_key',ctypes.c_uint8*32),('side',ctypes.c_uint8*8),('send_nonce',ctypes.c_uint32),('receive_nonce',ctypes.c_uint32),('role',ctypes.c_uint8)]

def hkdf(key:bytes, n:int, info:bytes)->bytes:
    prk=hmac.new(bytes(32),key,hashlib.sha256).digest()
    out=b''; prev=b''; c=1
    while len(out)<n:
        prev=hmac.new(prk,prev+info+bytes([c]),hashlib.sha256).digest(); out+=prev; c+=1
    return out[:n]

def hx(b:bytes)->bytes: return b.hex().encode('ascii')

def ref_relay(k,side): return b'please relay '+hx(hkdf(k,32,b'transit_relay_token'))+b' for side '+hx(side)+b'\n'
def ref_role(k,sender):
    if sender: return b'transit sender '+hx(hkdf(k,32,b'transit_sender'))+b' ready\n\n'
    return b'transit receiver '+hx(hkdf(k,32,b'transit_receiver'))+b' ready\n\n'

def load_sodium():
    for name in ('libsodium.so.23','libsodium.so'):
        try: return ctypes.CDLL(name)
        except OSError: pass
    for p in ('/lib/x86_64-linux-gnu/libsodium.so.23','/usr/lib/x86_64-linux-gnu/libsodium.so.23'):
        try: return ctypes.CDLL(p)
        except OSError: pass
    raise RuntimeError('libsodium not found')

sodium=load_sodium(); sodium.sodium_init()
sodium.crypto_secretbox_easy.argtypes=[ctypes.c_void_p,ctypes.c_void_p,ctypes.c_ulonglong,ctypes.c_void_p,ctypes.c_void_p]

def ref_frame(k,role,counter,plain):
    info=b'transit_record_sender_key' if role==1 else b'transit_record_receiver_key'
    rk=hkdf(k,32,info); nonce=counter.to_bytes(24,'big')
    c=(ctypes.c_ubyte*(len(plain)+16))(); m=(ctypes.c_ubyte*len(plain)).from_buffer_copy(plain) if plain else None
    nb=(ctypes.c_ubyte*24).from_buffer_copy(nonce); kb=(ctypes.c_ubyte*32).from_buffer_copy(rk)
    rc=sodium.crypto_secretbox_easy(c,m,len(plain),nb,kb)
    if rc: raise RuntimeError('secretbox failed')
    packet=nonce+bytes(c)
    return len(packet).to_bytes(4,'big')+packet

with tempfile.TemporaryDirectory(prefix='uw-transit-') as td:
    so=pathlib.Path(td)/'libuw.so'
    subprocess.check_call(['cc','-shared','-fPIC','-O2','-std=c99','-I',str(SRC),str(SRC/'uw_transit.c'),str(SRC/'uw_secretbox.c'),str(SRC/'uw_sha256.c'),str(SRC/'uw_hkdf.c'),'-o',str(so)])
    lib=ctypes.CDLL(str(so))
    u8p=ctypes.POINTER(ctypes.c_uint8)
    lib.uw_transit_derive_key.argtypes=[u8p,u8p]; lib.uw_transit_derive_key.restype=ctypes.c_int
    lib.uw_transit_init.argtypes=[ctypes.POINTER(Transit),ctypes.c_int,u8p,u8p]; lib.uw_transit_init.restype=ctypes.c_int
    lib.uw_transit_build_relay_handshake.argtypes=[ctypes.POINTER(Transit),ctypes.c_char_p,ctypes.c_size_t,ctypes.POINTER(ctypes.c_size_t)]; lib.uw_transit_build_relay_handshake.restype=ctypes.c_int
    lib.uw_transit_build_role_handshake.argtypes=list(lib.uw_transit_build_relay_handshake.argtypes); lib.uw_transit_build_role_handshake.restype=ctypes.c_int
    lib.uw_transit_seal_record.argtypes=[ctypes.POINTER(Transit),u8p,ctypes.c_size_t,u8p,ctypes.c_size_t,ctypes.POINTER(ctypes.c_size_t)]; lib.uw_transit_seal_record.restype=ctypes.c_int

    for i in range(50):
        master=hashlib.sha256(b'master'+i.to_bytes(2,'big')).digest(); side=hashlib.sha256(b'side'+i.to_bytes(2,'big')).digest()[:8]
        mb=(ctypes.c_uint8*32).from_buffer_copy(master); kb=(ctypes.c_uint8*32)()
        assert lib.uw_transit_derive_key(mb,kb)==1
        key=bytes(kb); assert key==hkdf(master,32,b'lothar.com/wormhole/text-or-file-xfer/transit-key')
        role=1 if i&1==0 else 2; sb=(ctypes.c_uint8*8).from_buffer_copy(side); t=Transit(); assert lib.uw_transit_init(ctypes.byref(t),role,kb,sb)==1
        out=ctypes.create_string_buffer(128); n=ctypes.c_size_t()
        assert lib.uw_transit_build_relay_handshake(ctypes.byref(t),out,128,ctypes.byref(n))==1; assert out.raw[:n.value]==ref_relay(key,side)
        assert lib.uw_transit_build_role_handshake(ctypes.byref(t),out,128,ctypes.byref(n))==1; assert out.raw[:n.value]==ref_role(key,role==1)
        for counter,plen in ((0,0),(1,1),(2,17),(3,512)):
            plain=hashlib.shake_256(b'p'+i.to_bytes(2,'big')+counter.to_bytes(2,'big')).digest(plen)
            # Fresh state with desired practical counter.
            t.send_nonce=counter
            pb=(ctypes.c_uint8*plen).from_buffer_copy(plain) if plen else None
            frame=(ctypes.c_uint8*556)(); fn=ctypes.c_size_t()
            assert lib.uw_transit_seal_record(ctypes.byref(t),pb,plen,frame,556,ctypes.byref(fn))==1
            assert bytes(frame[:fn.value])==ref_frame(key,role,counter,plain)
print('PASS: 50 current-Python Transit key/relay/role vectors and 200 libsodium record vectors')
