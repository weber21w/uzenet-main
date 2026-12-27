#!/usr/bin/env python3
"""Measure actual AVR redraw calls, controller edges and corrupt mouse reports.

Uses physical controller packets and read-only SRAM/profiler/logic diagnostics.
The emulator cannot qualify a particular physical Hyperkin mouse.
"""
import ast,hashlib,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
tree=ast.parse((ROOT/'tests/test_title_menu.py').read_text());nodes=[]
for n in tree.body:
    if isinstance(n,ast.Try):break
    nodes.append(n)
ns={'__file__':str(ROOT/'tests/test_title_menu.py')}
exec(compile(ast.Module(body=nodes,type_ignores=[]),'render-fixture','exec'),ns)
a=ns['a'];symbols=ns['symbols'];cases=[]
def click(g,x,y,port=0):
    g.position(x,y,port);g.mouse(port,left=True);g.run(3);g.mouse(port);g.run(6)
def idle_calls(g,fields=90):
    g.cmd('PROFILE ON');g.cmd('PROFILE CLEAR');g.run(fields)
    # Emulator PCs are instruction words; ELF symbols are byte addresses.
    hits=g.cmd(f'READ_PROFILE {symbols["SetTile"]//2} 1')['samples'][0]['hits']
    g.cmd('PROFILE OFF');return hits
def trace(g):
    # Controller latch/clock plus interrupt entry/exit.
    g.cmd('LOGIC_TRACE MASK 12672');g.cmd('LOGIC_TRACE CLEAR');g.cmd('LOGIC_TRACE ENABLE');g.run(6)
    g.cmd('LOGIC_TRACE DISABLE');status=g.cmd('LOGIC_TRACE STATUS');events=[]
    seq=status['first_seq'];end=seq+status['count']
    while seq<end:
        part=g.cmd(f'LOGIC_TRACE READ {seq} 384');events+=part['events'];seq=part['next_seq']
    packets=[];packet=None
    for e in events:
        if e['type']=='CTR_LATCH' and e['value']:
            if packet and len(packet['falls'])==len(packet['rises'])==32:packets.append(packet)
            packet={'latch_on':e['abs_cycle'],'falls':[],'rises':[],'interrupts':0}
        elif packet:
            if e['type']=='CTR_LATCH':packet['latch_off']=e['abs_cycle']
            if e['type']=='CTR_CLOCK':packet['rises' if e['value'] else 'falls'].append(e['abs_cycle'])
            if e['type']=='IRQ_ENTER':packet['interrupts']+=1
    if packet and len(packet['falls'])==len(packet['rises'])==32:packets.append(packet)
    assert len(packets)>=2,(len(packets),events[:8])
    def delta(new,old):return (new-old)&0xffffffff
    clock=28636360/1e6
    result={
        'packets':len(packets),
        'latch_us_min':min(delta(p['latch_off'],p['latch_on']) for p in packets)/clock,
        'post_latch_us_min':min(delta(p['falls'][0],p['latch_off']) for p in packets)/clock,
        'low_us_min':min(delta(r,f) for p in packets for f,r in zip(p['falls'],p['rises']))/clock,
        'high_us_min':min(delta(p['falls'][i+1],p['rises'][i]) for p in packets for i in range(31))/clock,
        'word_gap_us_min':min(delta(p['falls'][16],p['rises'][15]) for p in packets)/clock,
        'interrupts_during_packets':sum(p['interrupts'] for p in packets),
    }
    assert result['latch_us_min']>=12 and result['post_latch_us_min']>=12,result
    assert result['low_us_min']>=8 and result['high_us_min']>=8,result
    assert result['word_gap_us_min']>=24 and result['interrupts_during_packets']>0,result
    return result
try:
    for route in [0,7]:
        for port in [0,1]:
            g=ns['Game'](f'render-mouse-{route}-{port}',route)
            try:
                g.run(180);g.mouse(port);g.run(5)
                title_calls=idle_calls(g);assert title_calls==0,title_calls
                timing=trace(g)
                g.screenshot(f'title-{route}-{port}.png')
                click(g,100,96,port);g.run(100)
                assert g.byte('fwidth')==15 and not(g.byte('flags')&4)
                board_calls=idle_calls(g);assert board_calls==0,board_calls
                click(g,120,24,port);assert g.byte('menuOpen')
                menu_calls=idle_calls(g);assert menu_calls==0,menu_calls
                g.screenshot(f'menu-{route}-{port}.png')
                # No footer text, and a mouse hover still updates the selection.
                row=g.mem('vram',21,22*32+7);assert set(row)=={22},list(row)
                g.position(100,13*8,port);g.mouse(port);g.run(6);assert g.byte('menuSelection')==3
                click(g,100,13*8,port);assert g.byte('nextSkill')!=g.byte('skill')
                g.mouse(port,right=True);g.run(3);g.mouse(port);g.run(8)
                assert not g.byte('menuOpen')
                assert g.byte('hudFace')!=255 and int.from_bytes(g.mem('hudTime',2),'little')!=32768
                assert idle_calls(g)==0
                g.position(128,136,port);g.mouse(port);g.run(6)
                before=g.mem('players',19,port*19)
                # A corrupted reserved bit carrying phantom buttons and huge
                # motion must not affect the cursor, button state or board.
                malformed=0x8001|0x300|(0xffff<<16)
                g.cmd(f'PACKET_INPUT {port} {malformed} 32');g.run(8)
                after=g.mem('players',19,port*19)
                assert after[:4]==before[:4] and after[10:14]==before[10:14]
                assert not(g.byte('flags')&4)
                # Missing signature cannot turn a mouse into a pad for one frame.
                g.cmd(f'PACKET_INPUT {port} 256 16');g.run(3)
                assert g.mem('players',1,port*19+5)==b'\x01' and not(g.byte('flags')&4)
                g.mouse(port);g.run(6)
                # Real presses and releases are accepted without debounce lag.
                g.mouse(port,left=True);press_delay=1
                while not g.mem('players',1,port*19+10)[0] and press_delay<4:g.run(1);press_delay+=1
                assert press_delay<=3
                g.mouse(port);release_delay=1
                while not(g.byte('flags')&4) and release_delay<4:g.run(1);release_delay+=1
                assert release_delay<=3 and g.byte('flags')&4
                cases.append({'route':route,'port':port,'title_settile_calls':title_calls,
                    'idle_board_settile_calls':board_calls,'idle_menu_settile_calls':menu_calls,
                    'timing':timing,'press_fields':press_delay,'reveal_fields':release_delay})
                print('PASS',cases[-1],flush=True)
            finally:g.close()
finally:
    (a.output/'result.json').write_text(json.dumps({'passed':len(cases)==4,'cases':cases,
        'rom_sha256':hashlib.sha256((ROOT/'default/uzesweeper.uze').read_bytes()).hexdigest()},indent=2)+'\n')
