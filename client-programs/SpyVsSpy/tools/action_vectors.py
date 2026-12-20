"""Inputs for original instruction / native action comparisons, not a port model."""
import json
from action_assets import extract_action_data
from transition_vectors import cases as transition_cases


def cases(rom):
    base=transition_cases(rom)[0];rows=[]
    meta=json.loads(extract_action_data(rom)[0]['actions/metadata.json'])
    def add(name,kind,actor=0,argument=0,patch=None,seed=0):
        b=bytearray(base[4]);b[0x7b]=0;b[0xe2]=0;b[0xe0]=5
        b[0x5e]=0x1b;b[0x5f]=0xd2
        for a in (0,32):
            for p,v in ((0x2e,0),(0x2f,0),(0x30,1),(0x37,0)):b[a+p]=v
        b[0x9d]=1;b[0x9e]=1
        b[0xa3:0xa7]=bytes([0x3b,0xa0,0xb7,0xa1])
        if patch:
            for p,v in patch.items():b[p]=v
        rows.append((name,kind,actor,argument,bytes(b),base[5],base[6],seed))
    for kind in range(34):add(f'entry-{kind}',kind)
    for actor in (0,32):
        lower=bool(actor);idpos=0x9d+lower;params=0xa7+5*lower
        for value in range(256):
            add(f'cache-{actor}-{value}',8 if lower else 7,patch={actor+0x37:value,actor+0x2e:value&1,actor+0x2f:value&2})
            add(f'script-pointer-{actor}-{value}',10 if lower else 9,patch={idpos:value})
            add(f'record-pointer-{actor}-{value}',12 if lower else 11,patch={0x8c:value})
            add(f'finish-{actor}-{value}',6 if lower else 5,patch={idpos:value,actor+0x26:value^255})
            for kind in ((24,26) if lower else (23,25)):
                add(f'delta-{kind}-{actor}-{value}',kind,patch={params+1:value,params+2:value*73&255,
                    actor+0x1e:value*17&255,actor+0x1f:value^255})
            add(f'advance-{actor}-{value}',18 if lower else 17,patch={actor+0x37:255,idpos:value,
                params:37,params+1:254,params+2:2,params+3:value&1,params+4:value&2,params+13:3})
            add(f'boundary-{actor}-{value}',27,actor,patch={actor+0x1e:value,actor+0x1f:value*73&255})
        for record in (r for r in meta['records'] if r['actor']==actor):
            pointer=record['source'];ptr=0xa3+(2 if lower else 0)
            add(f'record-copy-{actor}-{record["index"]}',14 if lower else 13,
                patch={ptr:pointer&255,ptr+1:pointer>>8})
        for script in (s for s in meta['scripts'] if s['actor']==actor):
            for index in range(len(script['tokens'])+1):
                add(f'script-step-{actor}-{script["action"]}-{index}',2 if lower else 1,
                    patch={actor+0x37:script['action'],actor+0x2e:index,actor+0x30:script['action']},seed=0x0a)
        for action in range(1,28):
            for active in (0,128):
                for seed in (0,2,8,10):add(f'sound-{actor}-{action}-{active}-{seed}',16 if lower else 15,
                    patch={idpos:action,actor+0x1d:active},seed=seed)
    # Exercise the complete original action timelines, using each original
    # result as the next call input. Expectations still execute ROM code.
    from py65.devices.mpu6502 import MPU
    from action_oracle import reference
    spec=(0xa333,'spy_actions_both_a333',None)
    for actor in (0,32):
        for action in range(1,28):
            add(f'timeline-{actor}-{action}-0',0,patch={actor+0x37:action},seed=0x0a)
            row=rows[-1]
            for step in range(10000):
                after,video,waits,samples,_,delays,io=reference(MPU,rom,spec,0,0,row[4],row[5],row[6],apu_seed=0x0a)
                assert waits==samples==0 and delays==(0,0,0)
                if after[actor+0x37]==0:break
                assert step<9999,('Nonterminating original action',actor,action)
                row=(f'timeline-{actor}-{action}-{step+1}',0,0,0,after,video,row[6],0x0a)
                rows.append(row)
    for actor in (0,32):
        ptr=0xa3+(2 if actor else 0)
        for address in range(256):
            add(f'ram-record-copy-{actor}-{address}',14 if actor else 13,
                patch={ptr:address,ptr+1:0})
    for value in range(256):
        for seed in (0,0x0a):add(f'direct-command-{value}-{seed}',28,argument=value,seed=seed)
        add(f'direct-inhibit-{value}',28,argument=value,patch={0xe2:value},seed=0xff)
        for flags in (0,2,255):add(f'direct-byte-{value}-{flags}',33,actor=value,patch={0xdf:flags,0xe0:value^255})
    for target in (0xd210,0xd21b,0xd1c1,0xd1e5):
        for seed in range(256):add(f'dispatch-{target:04x}-{seed}',29,actor=10,
                                  patch={0x5e:target&255,0x5f:target>>8},seed=seed)
    return rows
