#!/usr/bin/env python3
"""Check recording preservation and input-equivalence rejection boundaries."""
import gzip
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import zlib
from capture_mame_inp import FRAME, decode
from complete_sampled_replay import input_ledger
from replay_mame_cuzebox import verify_equivalent_inputs, NUM, DEN

root = Path(__file__).resolve().parents[2]
original = root/'assets/digdug-test.inp'
parent = root/'arcade/generated/mame-digdug-epochs/digdug-epochs.inp'
trace_path = root/'arcade/generated/mame-digdug-epochs/cuzebox-iter82-gameplay.trace.json.gz'
trace = json.loads(gzip.decompress(trace_path.read_bytes()))
report, movie = decode(parent)
inputs = [r['ports'] for r in movie['runs'] for _ in range(r['frames'])]
ledger = input_ledger(original, parent)
assert [e['input_frame'] for e in ledger['edited_values']] == [3544,4313,4973,6075,6185,6954]
assert not input_ledger(original, original)['edited_values']
assert verify_equivalent_inputs(inputs, inputs, trace['rows'], 1, trace['result']['round_transitions']) == 3183
checks = 3

def rejected(call):
    global checks
    try:
        call()
    except AssertionError:
        checks += 1
    else:
        raise AssertionError('Invalid evidence accepted')

with tempfile.TemporaryDirectory(prefix='digdug-sampling-check-') as temp:
    temp = Path(temp)
    header = original.read_bytes()[:64]
    rows = list(FRAME.iter_unpack(zlib.decompress(original.read_bytes()[64:])))
    # DIP, coin, P2 and timestamp changes must never be laundered into a ledger.
    for field, bit in [(4,1),(10,16),(8,16),(1,1)]:
        changed = rows.copy();row=list(changed[1600]);row[field]^=bit;changed[1600]=tuple(row)
        path=temp/f'forbidden-{field}-{bit}.inp'
        path.write_bytes(header+zlib.compress(b''.join(FRAME.pack(*r) for r in changed)))
        rejected(lambda: input_ledger(original,path))
    path=temp/'bad-header.inp';path.write_bytes(b'X'+original.read_bytes()[1:])
    rejected(lambda: input_ledger(original,path))
    target=[row.copy() for row in inputs];target[1551][5]^=2
    rejected(lambda:verify_equivalent_inputs(inputs,target,trace['rows'],1,trace['result']['round_transitions']))
    target=[row.copy() for row in inputs];target[1600][7]^=16
    rejected(lambda:verify_equivalent_inputs(inputs,target,trace['rows'],1,trace['result']['round_transitions']))
    # A known original direction transition lands on the second tick of
    # this synthetic two-tick group. Only its second sample may change.
    phase=list((NUM-DEN-1).to_bytes(4,'little'))
    group=dict(first_native_frame=3544,ticks=2,native_frame=3545,
               state={'arcade_game_state':[0]*13+phase})
    fixture=dict(result=dict(source_sha256=ledger['original_sha256'],passed=False,
                            native_anchor_frame=3544,input_delay_ticks=1,
                            elf_sha256='unit-test-only',port_fields=1,round_transitions=[]),rows=[group])
    fixture_path=temp/'group.trace.json.gz'
    fixture_path.write_bytes(gzip.compress(json.dumps(fixture).encode()))
    sampled=temp/'sampled.inp'
    subprocess.run([sys.executable,str(root/'arcade/tools/sample_mame_inp.py'),str(original),
                    '--port-trace',str(fixture_path),'--captured-groups','--output',str(sampled)],
                   check=True,capture_output=True,text=True)
    edits=input_ledger(original,sampled)['edited_values']
    assert edits==[dict(input_frame=3544,field='P1 directions',original=0,derived=2)]
    _,old=decode(original);_,new=decode(sampled)
    old_inputs=[r['ports'] for r in old['runs'] for _ in range(r['frames'])]
    new_inputs=[r['ports'] for r in new['runs'] for _ in range(r['frames'])]
    assert verify_equivalent_inputs(old_inputs,new_inputs,[group],1,[])==2
    rejected(lambda:verify_equivalent_inputs(old_inputs,old_inputs,[group],1,[]))
    checks+=2
    out=temp/'wrong-elf'
    r=subprocess.run([sys.executable,str(root/'arcade/tools/complete_sampled_replay.py'),
                      '--movie',str(parent),'--trace',str(trace_path),'--output-dir',str(out),
                      '--elf',str(root/'arcade/game-128k/DIGDUG-arcade-128k-iter81.elf')],
                     capture_output=True,text=True)
    assert r.returncode != 0 and 'another executable' in r.stderr and not out.exists()
    checks+=1
print(f'Sampled replay integrity: PASS ({checks} identity, preservation and negative-input checks)')
