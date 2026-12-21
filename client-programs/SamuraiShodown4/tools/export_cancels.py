"""Recover ordinary Ryu/Ken normal cancel gates; motion recognition is separate."""
import csv,json,hashlib,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/recovered-combat'
ROM=(ROOT/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
def word(r,p):return int.from_bytes(r[p:p+2],'little')
def main():
    normals=json.loads((OUT/'normals-recovery.json').read_text())
    windows=list(ROM[0x1f9c97:0x1f9ca3])
    assert windows==list(ROM[0x1f9ca3:0x1f9caf])==[8,8,2,8,8,2,8,8,8,8,8,8]
    for c in range(2):
        p=0x1f0000+word(ROM,0x1f9b79+c*2)
        assert ROM[p:p+24]==bytes(24) # No ordinary contact-chain matrix entries.
    vectors=[];counts={};files={};accepted={};executed={};chain_transitions=0
    for folder in sorted((ROOT/'build/reference-timing').glob('cancels-*')):
        path=folder/'cancel-gates.csv'
        if not path.exists():continue
        steps=list(csv.reader((folder/'cancel-steps.csv').open()))
        pending=None
        for row in csv.reader(path.open()):
            if len(row)!=4:raise AssertionError((path,row))
            tick,dispatch,pc,value=row
            if pc in ('c10e37','c10de6','c10cd6'):
                assert pending is None,(path,row)
                pending=(pc,bytes.fromhex(value),tick);continue
            assert pending is not None,(path,row)
            gate,r,t=pending;pending=None;actual=int(value)
            assert not r[0x27] and not r[0xc3] and not r[0x6f] and not r[0x5c] and not r[0xd3]
            char=r[0xa2];move=(6 if r[0x75] else 0)+(3 if r[0x76] else 0)+r[0x77]//2
            if gate=='c10e37':
                expected=int(r[4:6]==bytes((2,0)) and not r[0x30] and r[6] not in (14,16,18) and (r[6]!=10 or r[0xe1]!=0))
            elif gate=='c10de6':
                buttons=[i for i in range(8) if r[0x7d]&(1<<i) and (1<<i)&0x77]
                strength=(buttons[0]%4)*2 if buttons else 255
                expected=int(bool(buttons) and r[0x77]==strength)
            else:expected=0 # Verified zero chain matrix for both characters.
            assert expected==actual,(folder.name,t,gate,expected,actual)
            if gate=='c10de6' and actual:
                # Dispatch snapshots are taken before the fighter update.
                # Acceptance marks substate zero; initialization waits one tick.
                idx=int(dispatch)
                after=bytes.fromhex(steps[idx][3]);following=bytes.fromhex(steps[idx+1][3])
                assert after[7]==0 and following[7]==2,(folder.name,t)
                chain_transitions+=1
            counts[gate]=counts.get(gate,0)+1;accepted[gate]=accepted.get(gate,0)+actual
            if r[6]!=10 or r[7]!=2 or move>=12:continue
            entries=normals['fighters'][('ryu','ken')[char]]['scenarios'][move]['entries']
            prefix=0;age=None
            for e in entries:
                if e['address']==word(r,26):age=prefix+e['duration']-r[30]+1;break
                prefix+=e['duration']
            if age is None:continue # A chain can have selected its next move before loading its new animation.
            # Normal-chain handlers run after CA1B's decrement, before the
            # animation advances. Special recognition runs before that decrement.
            remaining=max(0,windows[move]-age+(gate=='c10e37'))
            assert r[0xe1]==remaining,(folder.name,t,gate,move,age,r[0xe1],remaining)
            if gate=='c10e37':vectors.append([char,move,age,255,actual])
            if gate=='c10de6':
                assert r[31]&0xc0==0x40
                if buttons:
                    button=buttons[0] if buttons[0]<3 else buttons[0]-1
                    vectors.append([char,move,age,button,actual])
        assert pending is None,path
        files[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
        step_path=folder/'cancel-steps.csv'
        files[str(step_path.relative_to(ROOT))]=hashlib.sha256(step_path.read_bytes()).hexdigest()
        for row in csv.reader((folder/'cancel-code.csv').open()):
            pc=int(row[1],16)
            if 0xc10cd6<=pc<=0xc10ee7 or 0xc1c2ea<=pc<=0xc1c31d or 0xc1c9fd<=pc<=0xc1ca1d or 0xc1fa14<=pc<=0xc1fa9a:executed.setdefault(pc,row)
    assert len(files)>=28 and len(vectors)>100 and chain_transitions==46
    header='/* Generated from BF:9C97/9CA3 by tools/export_cancels.py. */\n#ifndef SFA2_CANCEL_DATA_H\n#define SFA2_CANCEL_DATA_H\n#include "normal_moves.h"\nstatic const uint8_t normal_special_window[12] NORMAL_STORAGE={'+','.join(map(str,windows))+'};\n#endif\n'
    (ROOT/'fifo_display/cancel_data.h').write_text(header)
    (OUT/'cancel-vectors.txt').write_text('\n'.join(' '.join(map(str,v)) for v in vectors)+'\n')
    sys.path.insert(0,str(ROOT/'tools/vendor/sfa2-nochip/mos65xx-python'))
    from mos65xx import opcodes65816 as cpu
    listing=[]
    for pc,row in sorted(executed.items()):
        p=int(row[2]);ins=cpu.disassemble(ROM,pc&0x3fffff,pc,count=1,m=bool(p&32),x=bool(p&16))[0]
        listing.append(f'{pc:06X} {ins.text} ; DB={int(row[3]):02X}')
    (OUT/'cancel-executed.txt').write_text('\n'.join(listing)+'\n')
    report=dict(passed=True,gate_checks=counts,accepted=accepted,gameplay_vectors=len(vectors),chain_transitions=chain_transitions,data_bytes=12,
        windows=windows,rom_sha256=hashlib.sha256(ROM).hexdigest(),trace_sha256=files,
        exporter_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
        rules=['Special window begins at normal initialization; C1:FA7D loads fighter+E1 from BF:9C97.',
          'C1:CA17 decrements E1 on unfrozen normal updates; C1:C2F6 skips it during contact pause.',
          'C1:0E37-0EE7 special gate requires E1 nonzero for ordinary ground normals, not contact.',
          'C1:0DC6 checks terminal bit 7 before rapid-chain bit 6; C1:0DE6 accepts fresh matching-strength buttons.',
          'C1:0DD7 clears the normal substate; the selected chain initializes on the next unfrozen update.',
          'BF:9B79 points both fighters to zero ordinary contact-chain masks; C1:0CD6 rejects those chains.'],
        limitations=['Motion recognizer, negative edge, special startup/damage, and custom combos are separate recovery work.'])
    (OUT/'cancel-recovery.json').write_text(json.dumps(report,indent=2)+'\n')
    print({k:v for k,v in report.items() if k in ('passed','gate_checks','accepted','gameplay_vectors','windows','data_bytes')})
if __name__=='__main__':main()
