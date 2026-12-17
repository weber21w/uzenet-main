#!/usr/bin/env python3
"""Verify production Applesoft RND against original TAS and isolated ROM cases."""
import ctypes as C
import json
from pathlib import Path
import subprocess
import tempfile
from party_wire import Party
ROOT=Path(__file__).resolve().parents[1]

def main():
    data=json.loads((ROOT/'tests/fixtures/random_original.json').read_text());T=C.c_uint8*5
    with tempfile.TemporaryDirectory(prefix='oregon-rnd-') as temp:
        path=Path(temp)/'rng.so';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',str(ROOT/'oregon_random.c'),'-o',str(path)],check=True)
        lib=C.CDLL(str(path));lib.OregonRandomNext.argtypes=[T];lib.OregonRandomSeed.argtypes=[T,C.c_uint16]
        lib.OregonRandomRange.argtypes=[T,C.c_uint16];lib.OregonRandomRange.restype=C.c_uint16
        lib.OregonRandomFraction.argtypes=[T];lib.OregonRandomFraction.restype=C.c_uint32
        for raw,expected in data['positive_oracle_cases']:
            s=T.from_buffer_copy(bytes.fromhex(raw));lib.OregonRandomNext(s);assert bytes(s).hex()==expected,raw
        for n,expected in data['negative_integer_oracle_cases']:
            s=T.from_buffer_copy(bytes.fromhex('804fc75200'));lib.OregonRandomSeed(s,n);assert bytes(s).hex()==expected,n
        for chain in data['continuous_oracle_chains']:
            s=T.from_buffer_copy(bytes.fromhex(chain['initial']))
            for expected in chain['steps']:
                lib.OregonRandomNext(s);assert bytes(s).hex()==expected,(chain['initial'],expected,bytes(s).hex())
        # Whole recorded stream, without reinitializing between calls.
        state=T.from_buffer_copy(bytes.fromhex(data['calls'][0]['seed_before']))
        for call in data['calls']:
            assert bytes(state).hex().upper()==call['seed_before'],call
            arg=bytes.fromhex(call['argument'])
            if arg[0] and arg[1]&128:
                assert call['argument']=='83E0000000';lib.OregonRandomSeed(state,7)
            elif arg[0]:lib.OregonRandomNext(state)
            assert bytes(state).hex().upper()==call['seed_after'],call
        # MENU's linear-probe placement: ten draws, then the leader replaces slot 0.
        p=Party();lib.OregonPartyRandomReset.argtypes=[C.POINTER(Party)];lib.OregonPartyRandomReset(C.byref(p))
        lib.OregonPartyRandomRange.argtypes=[C.POINTER(Party),C.c_uint16];lib.OregonPartyRandomRange.restype=C.c_uint16
        slots=['']*10
        for name in ('Zeke','Jed','Anna','Mary','Joey','Beth','John','Sara','Henry','Emily'):
            k=lib.OregonPartyRandomRange(C.byref(p),10)
            while slots[k]:k=(k+1)%10
            slots[k]=name
        assert slots[1:5]==['Sara','Mary','Beth','John']
        assert bytes(p.random_state).hex()=='806fc5089f'
        # Range conversion must equal exact rational scaling of the resulting
        # stored float for all non-unity states in this sampled corpus.
        for raw,_ in data['positive_oracle_cases'][:512]:
            for scale in (3,10,41,100,256,65535):
                s=T.from_buffer_copy(bytes.fromhex(raw));result=lib.OregonRandomRange(s,scale)
                exponent=s[0];mantissa=int.from_bytes(bytes(s)[1:],'big')|0x80000000
                expected=0 if exponent==0 else (mantissa*scale)>>(160-exponent)
                assert result==expected,(raw,scale,result,expected)
        edges=json.loads((ROOT/'tests/fixtures/range_edges_original.json').read_text())['cases']
        for edge in edges:
            state=T.from_buffer_copy(bytes.fromhex(edge['seed_before']))
            assert lib.OregonRandomRange(state,edge['scale'])==edge['original_result']
            assert bytes(state).hex()==edge['seed_after']
            assert edge['old_projection_result']!=edge['original_result']
    report={'original_range_edge_cases':len(edges),'tas_random_calls':len(data['calls']),'tas_entire_rng_stream':'MATCH',
            'isolated_positive_seed_cases':len(data['positive_oracle_cases']),
            'isolated_negative_integer_seed_cases':len(data['negative_integer_oracle_cases']),
            'continuous_oracle_steps':sum(len(c['steps']) for c in data['continuous_oracle_chains']),
            'default_names':slots[1:5],'default_name_rng_state':'806fc5089f',
            'scope':'Five-byte RNG and sampled integer ranges; continuous event call order is checked separately by verify_trade_game.py and compare_tas_gameplay.py'}
    (ROOT/'tests/results/oregon_random.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
