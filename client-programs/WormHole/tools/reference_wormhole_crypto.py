#!/usr/bin/env python3
"""Independent Stage-3 vector generator.

Uses only Python stdlib for Magic-Wormhole HKDF/phase derivation and the system
libsodium runtime for SecretBox. It deliberately does not import UzeWormhole C.
"""
from __future__ import annotations
import ctypes, ctypes.util, hashlib, hmac, json

MASTER=bytes.fromhex("9218e4899092f1e900e2dfcec114438a7000fd60e661b1e9307c645ebd1018b7")
SIDE="0123456789"
PHASE="version"
NONCE=bytes(range(24))
PLAINTEXT=json.dumps({"app_versions": {}}).encode("utf-8")

def hkdf(ikm: bytes, info: bytes, n: int=32) -> bytes:
    # RFC5869 with salt=None: HashLen zero bytes. HMAC's zero padding makes an
    # empty HMAC key equivalent here, but use the explicit RFC value.
    prk=hmac.new(bytes(32),ikm,hashlib.sha256).digest()
    out=b""; t=b""; c=1
    while len(out)<n:
        t=hmac.new(prk,t+info+bytes([c]),hashlib.sha256).digest()
        out+=t; c+=1
    return out[:n]

def phase_key(master: bytes,side: str,phase: str) -> bytes:
    purpose=(b"wormhole:phase:"+hashlib.sha256(side.encode("ascii")).digest()+
             hashlib.sha256(phase.encode("ascii")).digest())
    return hkdf(master,purpose)

def secretbox_easy(key: bytes,nonce: bytes,msg: bytes) -> bytes:
    name=ctypes.util.find_library("sodium")
    if not name: raise SystemExit("libsodium runtime not found")
    lib=ctypes.CDLL(name); lib.sodium_init()
    fn=lib.crypto_secretbox_easy
    fn.argtypes=[ctypes.c_void_p,ctypes.c_void_p,ctypes.c_ulonglong,ctypes.c_void_p,ctypes.c_void_p]
    out=(ctypes.c_ubyte*(len(msg)+16))()
    m=(ctypes.c_ubyte*len(msg)).from_buffer_copy(msg) if msg else None
    nn=(ctypes.c_ubyte*24).from_buffer_copy(nonce); kk=(ctypes.c_ubyte*32).from_buffer_copy(key)
    if fn(out,m,len(msg),nn,kk)!=0: raise RuntimeError("crypto_secretbox_easy failed")
    return bytes(out)

def vector():
    dk=phase_key(MASTER,SIDE,PHASE)
    box=secretbox_easy(dk,NONCE,PLAINTEXT)
    return {
        "master_key": MASTER.hex(), "side": SIDE, "phase": PHASE,
        "phase_key": dk.hex(), "verifier": hkdf(MASTER,b"wormhole:verifier").hex(),
        "nonce": NONCE.hex(), "plaintext_utf8": PLAINTEXT.decode(),
        "packet": (NONCE+box).hex(),
    }

if __name__=="__main__": print(json.dumps(vector(),indent=2,sort_keys=True))
