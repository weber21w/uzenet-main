#!/usr/bin/env python3
"""Cross-check UzeWormhole SecretBox against the installed libsodium runtime."""
from __future__ import annotations
import ctypes, ctypes.util, hashlib, os, pathlib, subprocess, tempfile
ROOT=pathlib.Path(__file__).resolve().parents[1]

def sodium():
    name=ctypes.util.find_library("sodium")
    if not name: raise SystemExit("libsodium runtime not found")
    lib=ctypes.CDLL(name); lib.sodium_init()
    lib.crypto_secretbox_easy.argtypes=[ctypes.c_void_p,ctypes.c_void_p,ctypes.c_ulonglong,ctypes.c_void_p,ctypes.c_void_p]
    return lib

def arr(b): return (ctypes.c_ubyte*len(b)).from_buffer_copy(b) if b else None

def main():
    lib=sodium()
    with tempfile.TemporaryDirectory(prefix="uw-sb-") as td:
        so=pathlib.Path(td)/"libuwsb.so"
        subprocess.check_call([os.environ.get("CC","cc"),"-shared","-fPIC","-O2","-std=c99",
                               "-I",str(ROOT),str(ROOT/"uw_secretbox.c"),"-o",str(so)])
        uw=ctypes.CDLL(str(so))
        uw.uw_secretbox_seal.argtypes=[ctypes.c_void_p,ctypes.c_void_p,ctypes.c_void_p,ctypes.c_size_t,
                                      ctypes.c_void_p,ctypes.c_size_t,ctypes.POINTER(ctypes.c_size_t)]
        for i,n in enumerate([0,1,2,15,16,17,31,32,33,63,64,65,127,128,255]+list(range(3,38))):
            seed=hashlib.sha512(f"UzeWormhole SecretBox {i}".encode()).digest()
            key=hashlib.sha256(seed+b"k").digest(); nonce=hashlib.sha256(seed+b"n").digest()[:24]
            msg=(hashlib.sha512(seed+b"m").digest()*((n+63)//64))[:n]
            c_out=(ctypes.c_ubyte*(n+40))(); clen=ctypes.c_size_t()
            if uw.uw_secretbox_seal(arr(key),arr(nonce),arr(msg),n,c_out,n+40,ctypes.byref(clen))!=1: raise SystemExit(f"C seal failed case {i}")
            s_out=(ctypes.c_ubyte*(n+16))()
            if lib.crypto_secretbox_easy(s_out,arr(msg),n,arr(nonce),arr(key))!=0: raise SystemExit("libsodium failed")
            expected=nonce+bytes(s_out)
            if clen.value!=len(expected) or bytes(c_out)!=expected: raise SystemExit(f"mismatch case {i}, len={n}")
    print("PASS: 50 C/libsodium XSalsa20-Poly1305 interoperability vectors")
if __name__=="__main__": main()
