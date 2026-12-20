#!/usr/bin/env python3
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
ws=(ROOT/'window_server.c').read_text(); wsh=(ROOT/'window_server.h').read_text()
vm=(ROOT/'uos_vm.c').read_text(); vmh=(ROOT/'uos_vm.h').read_text()
calc=(ROOT/'vm/calculator.uos').read_text(); mine=(ROOT/'vm/minesweeper.uos').read_text(); p48=(ROOT/'vm/puzzle2048.uos').read_text()
ci=(ROOT/'vm/generated/calculator.inc').read_text(); mi=(ROOT/'vm/generated/minesweeper.inc').read_text(); pi=(ROOT/'vm/generated/puzzle2048.inc').read_text()
main=(ROOT/'main.c').read_text(); mk=(ROOT/'default/Makefile').read_text()

for token in ['UOS_MSG_ACTIVATE','UOS_MSG_DEACTIVATE','UOS_MSG_KEY','UOS_MSG_PAINT',
              'UOS_DRAW_NUMBER','UOS_DRAW_MINE_CELL','UOS_DRAW_MINES','UOS_DRAW_2048']:
    assert token in wsh,token
assert 'UOS_APP_2048' in wsh
assert '#define WIN_W          112' in ws and '#define WIN_BYTES       14' in ws
assert '#define WS_ROWS_PER_SERVICE 32u' in ws
assert 'UosSpiTryWrite' in ws
assert 'server_may_draw' in ws and 'uos_audio_bank_ready' in ws
assert 'if(job.type!=JOB_NONE){ service_job(); return; }' in ws
for x in ['JOB_MOVE','JOB_FOCUS','JOB_MINE_CELL','JOB_2048_BOARD']:
    assert x in ws,x
assert 'try_write_2048_board_row' in ws and 'P2048_BOARD_BYTES 10u' in ws
assert 'UosWindowServerBusy' in ws and 'begin_move(app,nx,ny)' in ws
assert '0x80u|(uint8_t)c' in ws

# 2048 controls deliberately leave D-pad to the pointer.
assert 'input->raw_pressed&BTN_Y' in ws and 'dir=1u' in ws
assert 'input->raw_pressed&BTN_A' in ws and 'dir=2u' in ws
assert 'input->raw_pressed&BTN_X' in ws and 'dir=3u' in ws
assert 'input->raw_pressed&BTN_B' in ws and 'dir=4u' in ws
assert 'in_2048_board(px,py)' in ws

# VM scheduler blocking: idle apps do not dispatch/cache-refill.
assert 'UOS_VM_WAIT_MSG=2' in vmh
assert 't->state=UOS_VM_WAIT_MSG;' in vm
assert 'if(t->state==UOS_VM_WAIT_MSG) t->state=UOS_VM_READY;' in vm
assert 'uint8_t UosVmRunnable' in vm
assert 'OP_UOS_DRAW_2048' in vm and 'OP_UOS_2048_MOVE' in vm and 'OP_UOS_2048_RESET' in vm
assert 'uos_2048_merge4' in vm and 'uos_2048_move' in vm
assert 'if(t->v[0]) *yielded=1;' in vm

for text in ['UOSCALL WAIT_MESSAGE','UOSCALL DRAW_NUMBER','UOSCALL SUBMIT_DRAW','UOSCALL YIELD']:
    assert text in calc,text
for text in ['UOSCALL WAIT_MESSAGE','LLOADR V3, V2','LSTORER V3, V2',
             'UOSCALL DRAW_MINE_CELL','UOSCALL DRAW_MINES','UOSCALL SUBMIT_DRAW']:
    assert text in mine,text
for text in ['UOSCALL WAIT_MESSAGE','UOSCALL 2048_RESET','UOSCALL 2048_MOVE','UOSCALL DRAW_2048','UOSCALL SUBMIT_DRAW']:
    assert text in p48,text
cm=re.search(r'UOS_VM_CALCULATOR_CODE_SIZE\s+(\d+)u',ci)
mm=re.search(r'UOS_VM_MINES_CODE_SIZE\s+(\d+)u',mi)
pm=re.search(r'UOS_VM_2048_CODE_SIZE\s+(\d+)u',pi)
assert cm and int(cm.group(1))<=128
assert mm and int(mm.group(1))<=384
assert pm and int(pm.group(1))<=128

for decl in ['calculator_task','mines_task','puzzle2048_task']:
    assert f'static UosVmTask {decl};' in main
assert 'UosWindowServerInit(&calculator_task,&mines_task,&puzzle2048_task);' in main
assert 'server_was_busy=UosWindowServerBusy();' in main
assert 'if(server_was_busy || UosWindowServerBusy()) continue;' in main
for run in ['run_task(&calculator_task);','run_task(&mines_task);','run_task(&puzzle2048_task);']:
    assert run in main
assert 'compile_vm_2048.py' in mk and 'keyboard.o' not in mk

print('PASS: UNOS pass29 compositor-priority three-VM window-server contract')
print('  server jobs: <=32 row writes/service, audio-preemptible, VM suppressed while busy')
print('  apps: calculator',cm.group(1),'B; Minesweeper',mm.group(1),'B; 2048',pm.group(1),'B')
print('  2048 board repaint: 10 bytes x 80 rows; face diamond drives focused board')
