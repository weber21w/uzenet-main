#!/usr/bin/env python3
"""Restart a real AVR peer with two local mark intents still unconfirmed."""
import ast
from pathlib import Path

fixture=Path(__file__).with_name('test_network_room.py')
tree=ast.parse(fixture.read_text())
prefix=[]
for node in tree.body:
    if isinstance(node,ast.Try):
        setup=node
        break
    prefix.append(node)
namespace={'__file__':str(fixture)}
exec(compile(ast.Module(body=prefix,type_ignores=[]),str(fixture),'exec'),namespace)
# Reuse the real TLS/Identity, modem configuration, physical input and join
# setup; all following assertions operate on actual emulated AVR programs.
join=[]
for node in setup.body:
    join.append(node)
    if isinstance(node,ast.Assign) and ast.unparse(node.targets[0])=="report['joined']":break
try:
    exec(compile(ast.Module(body=join,type_ignores=[]),str(fixture),'exec'),namespace)
    exec(r'''
batch(20);press((256,0));settle()
assert mem(apis[0],'flags')[0]&4
confirmed=mem(apis[0],'field',300)
view=mem(apis[0],'viewfield',300)
w,h=mem(apis[0],'fwidth')[0],mem(apis[0],'fheight')[0]
gx,gy=mem(apis[0],'players',2,2)
target=min(((x,y) for x in range(w) for y in range(h) if cell(view,x,y)==0),key=lambda p:abs(p[0]-gx)+abs(p[1]-gy))
move_to(0,*target);settle();mark_stacks()
solo(0,60);solo(0,3,1);solo(0,3)
assert cell(mem(apis[0],'viewfield',300),*target)==0
assert drawn(apis[0],*target)==expected_tile(apis[0],13)
processes[1].terminate();processes[1].wait(timeout=10)
solo(0,1400)
assert mem(apis[0],'onlineActive')[0] and mem(apis[0],'coop',1,55)[0]
assert drawn(apis[0],*target)==expected_tile(apis[0],13)
# Capture another physical click while transport cleanup/re-entry is active.
solo(0,3,1);solo(0,3)
assert drawn(apis[0],*target)==expected_tile(apis[0],14)
assert mem(apis[0],'net',1,85)[0]+bool(int.from_bytes(mem(apis[0],'coop',2,46),'little'))==2
print('Retained flag and question while reconnecting',flush=True)
apis[1].close()
folder=a.output/'player-2';cfg=network.identities[1]['config'];apiPort=port()
log=(folder/'restarted.log').open('w');logs.append(log)
processes[1]=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str(cfg),'--api-port',str(apiPort),str(ROOT/'default/uzesweeper.uze')],cwd=folder,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
apis[1]=CUzeBoxApi(port=apiPort,timeout=15);apis[1].wait_ready(20);apis[1].sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
for slot in (0,1):command(apis[1],f'PACKET_INPUT {slot} 0 16')
solo(1,320);solo(1,3,32);solo(1,3);solo(1,3,256);solo(1,3)
for _ in range(500):
    batch(10)
    if all(mem(api,'net',1,87)[0] for api in apis) and not mem(apis[0],'coop',1,55)[0]:break
else:raise AssertionError(('Automatic recovery did not finish',debug()))
settle()
assert mem(apis[0],'field',300)==mem(apis[1],'field',300)==confirmed
assert cell(mem(apis[0],'viewfield',300),*target)==14
assert mem(apis[0],'coop',18,4)==mem(apis[1],'coop',18,4)
assert sum(int.from_bytes(mem(apis[0],'coop',2,o),'little') for o in (16,18))==2,'Mark intents were lost or applied twice'
stack_ranges=stack_ranges[:1]
report['stack_untouched_canary_bytes']=stack_margins()
report['disconnect_recovery']={'target':list(target),'pending_flag_and_question_retained':True,'exactly_two_mark_changes':True,'boards_equal':True}
report['passed']=True
print('PASS real AVR reconnect with retained FIFO, exact board and exactly-once mark intents',flush=True)
''',namespace)
finally:
    exec(r'''
(a.output/'results.json').write_text(json.dumps(report,indent=2)+'\n')
for api in apis:api.close()
for process in processes:
    if process.poll() is None:process.terminate()
    process.wait(timeout=10)
for log in logs:log.close()
network.stop();os.close(clock_fd)
''',namespace)
