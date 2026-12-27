#!/usr/bin/env python3
"""Real mouse menu, no-network fallback and optional copro/AVR audio checks."""
import ast,hashlib,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
tree=ast.parse((ROOT/'tests/test_title_menu.py').read_text());nodes=[]
for node in tree.body:
    if isinstance(node,ast.Try):break
    nodes.append(node)
ns={'__file__':str(ROOT/'tests/test_title_menu.py')}
exec(compile(ast.Module(body=nodes,type_ignores=[]),'title-fixture','exec'),ns)
a=ns['a'];Game=ns['Game'];cases=[]
def click(g,x,y,port=0):
    g.position(x,y,port);g.mouse(port,left=True);g.run(3);g.mouse(port);g.run(6)
def back(g,port=0):g.mouse(port,right=True);g.run(3);g.mouse(port);g.run(6)
def wait(g,condition,frames=2400):
    for _ in range(frames//8):
        if condition():return
        g.run(8)
    raise AssertionError(('condition timeout',g.byte('flags'),g.byte('onlineActive'),list(g.mem('net',42))))
def board(g):return g.mem('field',300)+g.mem('viewfield',300)+g.mem('safeRemaining',2)+g.mem('numflags')
try:
    for serial in [0,7]:
        for port in [0,1]:
            g=Game(f'menu-audio-{serial}-{port}',serial)
            try:
                g.run(180);print('BOOT',serial,port,{n:g.byte(n) for n in ['flags','Screen','pce_mix_mode','pce_rate_2x']},flush=True);assert g.title();assert g.byte('pce_mix_mode')==(1 if serial==7 else 0)
                g.cmd('STACK_PROBE ON')
                click(g,100,96,port);wait(g,lambda:g.byte('fwidth')==15)
                g.mouse(port);g.run(8);click(g,128,136,port);g.run(90)
                assert g.byte('flags')&4
                original=board(g);dimensions=g.mem('fwidth')+g.mem('fheight')
                click(g,120,24,port);assert g.byte('menuOpen')
                g.run(90);assert board(g)==original
                click(g,100,13*8,port) # Stage next difficulty.
                assert g.byte('nextSkill')!=g.byte('skill') and board(g)==original
                back(g,port);assert not g.byte('menuOpen') and board(g)==original
                click(g,120,24,port);click(g,100,14*8,port) # Custom editor, staged.
                click(g,24*8,14*8,port);back(g,port);back(g,port)
                assert board(g)==original and g.mem('fwidth')+g.mem('fheight')==dimensions
                click(g,120,24,port);click(g,100,20*8,port) # About identifies backend.
                assert g.byte('menuPage')==2
                g.screenshot(f'audio-{serial}-port-{port}.png');back(g,port);back(g,port)
                assert board(g)==original
                # Enter online from a started local board; no peer/backend is configured.
                click(g,120,24,port);click(g,100,12*8,port)
                wait(g,lambda:not g.byte('onlineActive'))
                assert board(g)==original and not g.byte('menuOpen')
                click(g,120,24,port);assert g.byte('menuOpen');back(g,port)
                assert g.byte('pce_mix_mode') in ([0] if serial==0 else [0,1])
                # Only the explicit reset applies staged custom dimensions.
                click(g,120,24,port);click(g,100,11*8,port);g.run(160)
                assert not(g.byte('flags')&4) and not any(g.mem('viewfield',300))
                assert g.byte('skill')==3 and g.byte('fwidth')==15 and g.byte('fheight')==10
                case={'serial_route':serial,'mouse_port':port,'passed':True,'stack':g.cmd('STACK_PROBE STATUS')}
                cases.append(case);print('PASS',case,flush=True)
            finally:g.close()
    # A mouse can start in the lobby without a modem; failure preserves the board.
    for port in [0,1]:
        g=Game(f'offline-lobby-{port}',0)
        try:
            click(g,100,120,port);wait(g,lambda:g.byte('onlineActive'));g.mouse(port);g.run(8)
            click(g,100,120,port);wait(g,lambda:g.mem('net',1,132)[0]==1,240)
            click(g,128,136,port);g.run(100);original=board(g)
            wait(g,lambda:not g.byte('onlineActive'))
            assert g.byte('fwidth') and board(g)==original
            g.screenshot(f'offline-lobby-port-{port}.png')
            cases.append({'scenario':'start with no modem','mouse_port':port,'passed':True})
            print('PASS offline lobby',port,flush=True)
        finally:g.close()
finally:
    (a.output/'result.json').write_text(json.dumps({'passed':len(cases)==6,'cases':cases,'rom_sha256':hashlib.sha256((ROOT/'default/uzesweeper.uze').read_bytes()).hexdigest()},indent=2)+'\n')
