"""Provenance for MKUTIL's source-owned, non-cryptographic gameplay RNG.

The source gives six bytes of signed16 state and unsigned32 LONG wrappers.
Signed overflow/narrowing is modeled as PS1 two's-complement wrapping; retail
instruction matching, initial hardware-counter seed and AI call order remain
unverified. This does not replace the current adapted AVR planner.
"""
import hashlib,re
from pathlib import Path
SOURCE=Path(__file__).resolve().parents[1]/'build/reference/umk3/src'
def evidence():
    util=(SOURCE/'MKUTIL.C').read_bytes();sony=(SOURCE/'MKSONY.H').read_bytes()
    assert hashlib.sha256(util).hexdigest()=='c1b94b898d130fa5e1344a1ec70bccd00bb326fb3687818c94ac631ba8b6a00d'
    text=re.sub(r'/\*.*?\*/|//[^\n]*','',util.decode(),flags=re.S)
    compact=re.sub(r'\s+','',text)
    for contract in (
        'or1=seed1;or2=seed2;addend=seed1*seed2/3;',
        'ret=(((or1^((or2<<5)+(addend<<3)-1))-or2)^addend);addend++;if(addend>or2)addend++;or1=or2;or2=ret;',
        'rand_num=nrand()*nrand();',
        'if(range==0)return(0);rnd=(LONG)random();result=(rnd%range)+1;',
        'rnd=(LONG)random();result=rnd>>7;result=result%1000;if(result<prob)'):
        assert contract in compact,contract
    assert re.search(rb'typedef\s+unsigned\s+int\s+LONG\s*;',sony)
    assert 'randomize(GetRCnt(RCntCNT1),GetRCnt(RCntCNT1));' in (SOURCE/'MKINIT.C').read_text()
    return dict(authority='MKUTIL.C randomize/nrand/random/randu/randper; MKSONY.H LONG; MKINIT hardware-counter seeds',source_sha256={n:hashlib.sha256((SOURCE/n).read_bytes()).hexdigest() for n in ('MKUTIL.C','MKSONY.H','MKINIT.C')},state_bytes=6,production_integrated=False,retail_instructions_verified=False)
