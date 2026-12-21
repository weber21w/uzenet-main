"""Native55Hz timestamps from real FIFO captures, strict charge and IRQ wrap.

The independent clock oracle seeds the IRQ at a completed presentation, then counts actual FIFO
samples. It never reconstructs the oracle from the runtime's four-bit stamp.
"""
import struct
from native_fixture import Scene


def exercise(api,symbols,reset):
    symbols['mk_input_queue']=symbols['walk_cache']+192
    s=Scene(api,symbols);cases=[];state={}
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def seed(irq,p=0,f=1):
        reset(f);s.write('mk_round_wins',[0,0]);s.write('mk_match_done',[0]);s.write('mk_no_combos',[1]);s.write('mk_no_repell',[255])
        base=s.camera()>>16;s.place_roots([(base+60)<<16,(base+250)<<16]);s.face_players()
        run('mk_input_ready');s.write('mk_input_raw',bytes(4));run('mk_simulated')
        # Seed outside Prepare's cached head/tail drain. The next real ISR
        # increments this known WORD value and publishes the first sample.
        run('mk_presented');s.write('input_irq_tick',struct.pack('<H',irq));s.write('mk_input_queue',bytes(36));s.write('mk_capture_input',[1])
        state.update(seed=irq,count=0,player=p)
    def ready():
        run('mk_input_ready');state['count']+=1
        irq=(state['seed']+state['count'])&65535;tick=irq*55//60
        assert word('mk_input_clock')==tick,(state,irq,tick,word('mk_input_clock'),'captured native WORD clock')
        assert val('mk_input_phase')==irq%12 and val('mk_input_tick')==int(irq%12!=1)
        q=raw('mk_input_queue',36);sample=struct.unpack_from('<H',q,((q[17]-1)&7)*2)[0]
        assert sample>>12==irq&15,'FIFO clock nibble lost capture order'
        return irq,tick
    def idle(p):
        for n in ('mk_action','mk_stance','mk_native_jump','mk_reaction','mk_guard_stun','mk_jump_height','mk_launch_height','mk_movement_done') :pair(n,p,0)
        pair('mk_button_mode',p,1)
    def simulate(key=0):
        keys=[0,0];keys[state['player']]=key;s.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for p in (0,1):
        for phase in range(12):
            for threshold in (80,81):
                seed(1200+phase,p);_,pressed=ready();simulate(256)
                assert word('mk_lk_stamp',p)==pressed
                for _ in range(100):
                    irq,tick=ready();age=(tick-pressed)&65535
                    if age==threshold:
                        simulate(0);break
                    assert age<threshold,'native charge boundary skipped'
                    simulate(256)
                else:raise AssertionError('native charge never reached boundary')
                expected=int(threshold>80)
                assert (val('mk_action',p)==12)==bool(expected),(p,phase,threshold,'actual roll dispatch at exact clock boundary')
                cases.append(dict(test='native elapsed charge80 refuses,81 accepts',player=p,phase=phase,elapsed=threshold))
    for p in (0,1):
        seed(0,p);_,tick=ready();assert tick==0;simulate(256)
        ready();idle(p);simulate(0)
        assert val('mk_action',p)==12,'get_tsl zero timestamp sentinel must return0x780'
        cases.append(dict(test='native get_tsl timestamp-zero sentinel',player=p))
        seed(65530,p);_,pressed=ready();simulate(256)
        for _ in range(10):
            irq,tick=ready()
            if irq==0:
                assert tick==0 and word('mk_input_elapsed')==5463,'native IRQ rollover jump'
                idle(p);simulate(0);assert val('mk_action',p)==12,'held charge lost WORD clock subtraction at rollover';break
            simulate(256)
        else:raise AssertionError('IRQ rollover not observed')
        cases.append(dict(test='held charge uses native WORD subtraction across IRQ65535->0',player=p))
        seed(65534,p,f=5);irq,tick=ready();assert irq==65535;simulate(0)
        irq,tick=ready();assert irq==0
        words('motion_history',p,0x11 if p==0 else 0x33);pair('motion_age',p,20);pair('motion_total',p,0);pair('motion_last_age',p,0)
        simulate(2)
        assert word('motion_history',p)==0 and val('mk_action',p)!=11,'pre-rollover direction timestamps remained valid after clock jump'
        # Fresh post-rollover closes must become legal normally.
        pair('mk_action',p,0);pair('mk_button_mode',p,1);pair('mk_movement_done',p,0)
        forward=128 if p==0 else 64
        for key in (0,0,forward,0,0,forward,0,0,2):ready();simulate(key)
        assert val('mk_action',p)==11,'fresh post-rollover Forward/Forward command failed'
        cases.append(dict(test='pre-wrap history expires; fresh post-wrap command accepts',player=p))
    assert raw('__bss_end',16)==bytes([165])*16,'button clock stack guard overwritten'
    return dict(passed=True,cases=cases)
