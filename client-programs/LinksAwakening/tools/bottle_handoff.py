"""Controller-only transitions between the embedded Field and Bottle programs."""
from pathlib import Path
import time
ROOT=Path(__file__).resolve().parents[1]
def cross(api,s,enter=True):
    from check_tail_chain import linked_symbols
    folder=ROOT/'default'/('chain-bottle' if enter else 'chain-field')
    new=linked_symbols(folder);program=(folder/'combat.bin').read_bytes()
    old=(ROOT/'default'/('chain-field' if enter else 'chain-bottle')/'combat.bin').read_bytes()
    probe=next(i for i,(a,b) in enumerate(zip(old,program)) if a!=b)
    guard=getattr(api,'bottle_handoff_guard',None)
    if guard:guard('before_flash',enter)
    retained=api.memory('SPIRAM',0x10f60,104) if not enter else None
    hp=api.memory('SRAM',s['actors']+3,1)
    api.command(f'SET_INPUT 0 {17 if enter else 33} 24')
    for _ in range(160):
        api.frames(20)
        if api.command('READ_REGS')['pc']>=0x7800:continue
        if api.memory('FLASH',probe,1)!=program[probe:probe+1]:continue
        if api.memory('SRAM',new['screen'],1)!=b'\4' or api.memory('SRAM',new['live_enabled'],1)!=b'\1':continue
        if api.memory('SRAM',new['interior'],1)!=bytes([241 if enter else 0]):continue
        if api.memory('SRAM',new['world_room'],1)!=bytes([22 if enter else 0x24]):continue
        if api.memory('SRAM',new['scroll_state'],1)!=b'\0':continue
        api.command(f'RUN_TO {new["opening_prepare_end"]//2}')
        for _ in range(1000):
            q=api.command('RUN_STATUS')
            if q['paused'] and not q['run_target_active']:break
            time.sleep(.005)
        else:raise TimeoutError('Bottle program handoff frame')
        assert api.memory('FLASH',0,len(program))==program
        s.clear();s.update(new)
        for n in ('live_error','live_missed','chain_error'):assert api.memory('SRAM',s[n],1)==b'\0',n
        assert api.memory('SRAM',s['music_underruns'],2)==bytes(2)
        assert api.memory('SRAM',s['actors']+3,1)==hp
        if retained is not None:assert api.memory('SPIRAM',0x10f60,104)==retained,'Bottle per-file progress changed across flash'
        if guard:guard('after_flash',enter)
        return dict(embedded_program_bytes=len(program),health_retained=True,bottle_state_retained=retained is not None)
    raise AssertionError(('Bottle embedded handoff',enter,api.command('READ_REGS')))
