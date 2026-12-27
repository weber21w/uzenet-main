#!/usr/bin/env python3
"""Verify and time the actual linked AVR HUD helper, with guarded VRAM."""
import argparse
import hashlib
import json
from pathlib import Path
from cuzebox_session import launch

root=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--elf',type=Path,default=root/'arcade/game-128k/DIGDUG-arcade-128k.elf')
p.add_argument('--baseline',type=Path,default=root/'arcade/game-128k/DIGDUG-arcade-128k-iter83.elf')
p.add_argument('--emulator',type=Path,default=root/'../../../cuzebox-ex/cuzebox')
a=p.parse_args()
probes=(0,1,9,10,99,100,999,1000,9999,10000,65535,65536,99999,100000,131071,0xffffffff)

def check(elf):
    result=dict(elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),checks=[])
    with launch(a.emulator,elf.with_suffix('.uze'),elf) as s:
        for units in probes:
            s.command('LOAD_ROM WAIT '+str(elf.with_suffix('.uze').resolve()))
            s.mark_stack();s.run_to('HudDigits')
            before=s.command('READ_REGS')
            # Isolate function cycles from scanline IRQs. This is a benchmark
            # fixture only; normal gameplay regressions keep interrupts enabled.
            s.command(f'WRITE_MEM IO 95 {before["sreg"]&127}')
            assert not s.command('READ_REGS')['sreg']&128
            s.command('WRITE_REG R24 11')
            for byte in range(4):s.command(f'WRITE_REG R{20+byte} {(units>>(8*byte))&255}')
            vram=s.memory('vram',1008)
            fixed='arcade_hud_pointers' in s.symbols
            cache=s.memory('arcade_hud_pointers',64) if fixed else None
            palette=s.memory('palette',226) if fixed else None
            before=s.command('READ_REGS');after=s.step_out()
            expected=vram.copy()
            text=str(units).rjust(5)[-5:]+'0'
            digits=[251 if ch==' ' else 208+int(ch) for ch in text]
            if fixed:
                expected_cache=cache.copy()
                for col,tile in enumerate(digits,11):
                    address=s.symbols['arcade_game_tiles']+(tile&127)*32
                    expected_cache[col*2:col*2+2]=list(address.to_bytes(2,'little'))
                assert s.memory('arcade_hud_pointers',64)==expected_cache
                assert s.memory('vram',1008)[56:]==vram[56:]
                assert s.memory('palette',226)==palette
            else:
                expected[39:45]=digits
                assert s.memory('vram',1008)==expected,(str(elf),units,'VRAM differs')
            assert after['regs'][1]==0 and not after['sreg']&128
            result['checks'].append(dict(units=units,cycles=(after['cycle']-before['cycle'])&0xffffffff))
        result.update(s.stack_usage())
    return result

result=check(a.elf);result['baseline']=check(a.baseline)
result['emulator_sha256']=hashlib.sha256(a.emulator.read_bytes()).hexdigest()
result['scope']='Isolated linked HudDigits; IRQs disabled for cycle timing; normal runtime covered separately'
for old,new in zip(result['baseline']['checks'],result['checks']):
    assert old['units']==new['units'] and new['cycles']<old['cycles'],(old,new)
    new['baseline_cycles']=old['cycles'];new['cycles_saved']=old['cycles']-new['cycles']
result['passed']=True
(a.elf.parent/'cuex-hud-digits.json').write_text(json.dumps(result,indent=2)+'\n')
print(f'AVR HUD digits: PASS ({len(probes)} score boundaries, VRAM guards, ABI zero register)')
row=next(r for r in result['checks'] if r['units']==99999)
print(f'Five-digit score: {row["baseline_cycles"]} -> {row["cycles"]} cycles ({row["cycles_saved"]} saved)')
