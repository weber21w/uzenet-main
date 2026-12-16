#!/usr/bin/env python3
"""Optional cross-check against the installed official python-spake2 package.
Run after: python3 -m pip install spake2
"""
from reference_spake2 import demo_vector, APPID_FILE
try:
    from spake2 import SPAKE2_Symmetric
except ImportError:
    raise SystemExit("python-spake2 is not installed; install package 'spake2' to run this optional cross-check")

v=demo_vector(); code=v["code"].encode("ascii")
ea=bytes.fromhex(v["entropy_a"]); eb=bytes.fromhex(v["entropy_b"])

def fixed(data):
    used=False
    def entropy(n):
        nonlocal used
        assert not used and n==64, (used,n)
        used=True
        return data
    return entropy

a=SPAKE2_Symmetric(code,idSymmetric=APPID_FILE,entropy_f=fixed(ea))
b=SPAKE2_Symmetric(code,idSymmetric=APPID_FILE,entropy_f=fixed(eb))
ma=a.start(); mb=b.start(); ka=a.finish(mb); kb=b.finish(ma)
assert ma.hex()==v["msg_a"]
assert mb.hex()==v["msg_b"]
assert ka==kb==bytes.fromhex(v["key"])
print("PASS: vectors match installed python-spake2")
