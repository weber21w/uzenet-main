#!/usr/bin/env python3
"""Build the C SPAKE2 core as a host shared library and compare a batch of
fixed pseudo-random cases with tools/reference_spake2.py. No network needed."""
from __future__ import annotations
import ctypes, random, subprocess, sys, tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from reference_spake2 import SymmetricPeer, APPID_FILE

with tempfile.TemporaryDirectory(prefix='uw-spake2-') as td:
    so=Path(td)/'libuwspake.so'
    subprocess.check_call(['cc','-O2','-fPIC','-shared','-I'+str(ROOT),
        str(ROOT/'uw_spake2.c'),str(ROOT/'uw_ed25519.c'),
        str(ROOT/'uw_sha256.c'),str(ROOT/'uw_hkdf.c'),'-o',str(so)])
    lib=ctypes.CDLL(str(so))
    U=ctypes.c_ubyte
    class State(ctypes.Structure):
        _fields_=[('x',U*32),('outbound_point',U*32),('started',U)]
    lib.uw_spake2_start.argtypes=[ctypes.POINTER(State),ctypes.POINTER(U),ctypes.c_size_t,ctypes.POINTER(U),ctypes.POINTER(U)]
    lib.uw_spake2_start.restype=ctypes.c_int
    lib.uw_spake2_finish.argtypes=[ctypes.POINTER(State),ctypes.POINTER(U),ctypes.c_size_t,ctypes.POINTER(U),ctypes.c_size_t,ctypes.POINTER(U),ctypes.POINTER(U)]
    lib.uw_spake2_finish.restype=ctypes.c_int
    def arr(b:bytes): return (U*len(b)).from_buffer_copy(b)
    rng=random.Random(0x555A2E)
    for n in range(50):
        code=(f'{100+n}-word{n}-test{n*n+7}').encode()
        ea=bytes(rng.randrange(256) for _ in range(64)); eb=bytes(rng.randrange(256) for _ in range(64))
        pa=SymmetricPeer(code,APPID_FILE,ea); pb=SymmetricPeer(code,APPID_FILE,eb)
        ma_ref=pa.start(); mb_ref=pb.start(); key_ref=pa.finish(mb_ref)
        assert key_ref==pb.finish(ma_ref)
        sa,sb=State(),State(); ma,mb=(U*33)(),(U*33)(); ka,kb=(U*32)(),(U*32)()
        ca,ia,eaa,eba=arr(code),arr(APPID_FILE),arr(ea),arr(eb)
        assert lib.uw_spake2_start(ctypes.byref(sa),ca,len(code),eaa,ma)==1
        assert lib.uw_spake2_start(ctypes.byref(sb),ca,len(code),eba,mb)==1
        assert bytes(ma)==ma_ref and bytes(mb)==mb_ref
        assert lib.uw_spake2_finish(ctypes.byref(sa),ca,len(code),ia,len(APPID_FILE),arr(bytes(mb)),ka)==1
        assert lib.uw_spake2_finish(ctypes.byref(sb),ca,len(code),ia,len(APPID_FILE),arr(bytes(ma)),kb)==1
        assert bytes(ka)==key_ref==bytes(kb)
print('PASS: 50 deterministic C/Python SPAKE2 interoperability vectors')
