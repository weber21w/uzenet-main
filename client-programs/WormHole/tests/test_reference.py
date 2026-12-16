#!/usr/bin/env python3
import json,sys
sys.path.insert(0,"../tools")
from reference_spake2 import *

def main():
    v=demo_vector()
    assert v["S"]=="6f00dae87c1be1a73b5922ef431cd8f57879569c222d22b1cd71e8546ab8e6f1"
    assert v["msg_a"]=="5306add75b7ae11f3a700d45f18feb031ff9da953d626bfd716ab0c969dbfa1550"
    assert v["msg_b"]=="53cf978aba3631d76f6b30c39ecb6b5dd89af08227d5962ce5c35e61eaf3048377"
    assert v["key"]=="9218e4899092f1e900e2dfcec114438a7000fd60e661b1e9307c645ebd1018b7"
    assert len(bytes.fromhex(v["msg_a"]))==33
    assert bytes.fromhex(v["msg_a"])[0:1]==b"S"
    assert len(bytes.fromhex(v["key"]))==32
    # Wrong password must not yield the same key.
    a=SymmetricPeer(b"123-purple-sausage",APPID_FILE,bytes(range(64)))
    b=SymmetricPeer(b"123-purple-sausages",APPID_FILE,bytes(reversed(range(64))))
    ma=a.start(); mb=b.start()
    assert a.finish(mb)!=b.finish(ma)
    print("PASS: dependency-free Magic-Wormhole SPAKE2 reference invariants")
    print("VECTOR_KEY="+v["key"])
if __name__=="__main__": main()
