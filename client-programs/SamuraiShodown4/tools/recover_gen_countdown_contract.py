"""Compare the ROM countdown routine's entry/exit state to recovered rules."""
import csv,hashlib,json,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/voice-states';sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
checks=active=pulses=terminals=0;proof={};initial={}
for mode in ('hit','block'):
    folder=O/'gen'/('countdown-state-'+mode);path=folder/'status-calls.csv';pending={}
    proof[path.relative_to(R).as_posix()]=sha(path)
    for row in csv.reader(path.open()):
        if row[0]!='combat':continue
        field,pc,actor,hp,kind=map(lambda v:int(v,16) if v.startswith('c6') else int(v),row[1:6])
        gates=list(map(int,row[6:11]));state=bytearray.fromhex(row[11])
        if pc==0xc6dbad:
            assert actor not in pending
            result=state.copy();target_hp=hp;exit_pc=0xc6dc14
            if hp&32768:
                for n in (3,4,5,10):result[n]=0
                exit_pc=0xc6dc21
            elif not any(gates) and kind not in (0x602,0x402) and state[4]:
                active+=1;result[4]-=1
                if result[4]==0:
                    result[10]=30;target_hp=(hp-int.from_bytes(state[:2],'little'))&65535
                    pulses+=1
                    if target_hp&32768:exit_pc=0xc6dca4
                    else:
                        result[3]=(result[3]-1)&255
                        if not result[3]:
                            for n in (3,4,5,10):result[n]=0
                            exit_pc=0xc6dce8;terminals+=1
                        else:result[4]=result[5];exit_pc=0xc6dcb0
                elif result[3]==1 and (result[5]-result[4])&255>=24:
                    for n in (3,4,5,10):result[n]=0
                    exit_pc=0xc6dce8;terminals+=1
                elif result[5]:result[10]=(result[10]-1)&255
            elif result[5]:result[10]=(result[10]-1)&255
            if actor==0x980 and state[3] and (mode,field//1800) not in initial:
                initial[(mode,field//1800)]=dict(damage=int.from_bytes(state[:2],'little'),count=state[3],timer=state[4],period=state[5])
            pending[actor]=(result,target_hp,exit_pc,field)
        else:
            assert actor in pending,(mode,row)
            expected,expected_hp,expected_pc,start=pending.pop(actor)
            assert (state,hp,pc)==(expected,expected_hp,expected_pc),(mode,field,actor,state.hex(),expected.hex(),hp,expected_hp,hex(pc),hex(expected_pc))
            checks+=1
    assert not pending
assert pulses==27 and terminals==3
assert all(v['count']==10 and v['period']==60 and v['damage']==key[1]+1 for key,v in initial.items())
rom=(R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
sys.path.insert(0,str(R/'tools/vendor/sfa2-nochip/mos65xx-python'))
from mos65xx import opcodes65816 as cpu
listing=[]
for first,last in ((0xc6dbad,0xc6dce9),(0xc1fe42,0xc1fe70)):
    listing.extend(f'{v.address:06X} {v.text}' for v in cpu.disassemble(rom[first&0x3fffff:last&0x3fffff],0,first,m=True,x=False))
(O/'gen-countdown-disassembly.txt').write_text('\n'.join(listing)+'\n')
report=dict(passed=True,source_rom_sha256=hashlib.sha256(rom).hexdigest(),matched_routine_calls=checks,
    eligible_updates=active,pulse_calls=pulses,forced_reactions=terminals,
    rules=dict(damage_word_offset=0x170,remaining_offset=0x173,timer_offset=0x174,period_offset=0x175,
        flash_timer_offset=0x17a,initial_remaining=10,period_updates=60,last_remaining=1,final_delay_updates=24,
        pulse_command=31,forced_reaction_command=1,flash_updates=30,
        freeze_gates=['$1B87','$1AAB','$1AB0','$1D7F','actor+$D2'],excluded_mode_words=[0x602,0x402],
        negative_hp_clears_status=True),
    source_sha256=proof,
    limitations=['Entry/exit replay covers these normal-health hit/block cases. KO branch, cancellation and other victims need targeted fixtures.',
        'Countdown counts routine-eligible actor updates. These are not interchangeable with elapsed video fields or a fixed wall-clock timer.',
        'Palette flash underflows when initially zero in the original routine; no such cosmetic behavior is enabled in the port.'])
(O/'countdown-contract-checks.json').write_text(json.dumps(report,indent=2)+'\n')
p=R/'assets/gen-countdown.json';resource=json.loads(p.read_text());resource['routine_contract']=report;p.write_text(json.dumps(resource,indent=2)+'\n')
p=R/'assets/sfx/voice_evidence.json';e=json.loads(p.read_text());e['gen_countdown_routine_contract']=report;p.write_text(json.dumps(e,indent=2)+'\n')
print('PASS:',checks,'matched ROM routine calls;',pulses,'pulse calls;',terminals,'forced reactions')
