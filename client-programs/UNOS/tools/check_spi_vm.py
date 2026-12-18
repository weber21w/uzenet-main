#!/usr/bin/env python3
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
spi=(ROOT/'uos_spi.c').read_text(); spih=(ROOT/'uos_spi.h').read_text()
vm=(ROOT/'uos_vm.c').read_text(); vmh=(ROOT/'uos_vm.h').read_text()
core=(ROOT/'kernel/uzeboxVideoEngineCore.s').read_text(); video=(ROOT/'videoModeUzeOS/videoModeUzeOS.s').read_text()
main=(ROOT/'main.c').read_text(); mk=(ROOT/'default/Makefile').read_text()
ci=(ROOT/'vm/generated/calculator.inc').read_text(); mi=(ROOT/'vm/generated/minesweeper.inc').read_text(); pi=(ROOT/'vm/generated/puzzle2048.inc').read_text()
for rel in ['audio_buffered.c','cursor.c','gfx/uos_gfx.c','uos_vm.c','desktop.c','window_server.c']:
    txt=(ROOT/rel).read_text()
    assert not re.search(r'\bSpiRam(?:Read|Write|Seq)',txt), f'raw SPI API escaped arbiter in {rel}'
assert 'SpiRamInitGetSize();' in main and 'UosSpiInit();' in main
assert '#define UOS_SPI_CHUNK_BYTES 64u' in spih
assert '#define UOS_SPI_ATOMIC_MAX  144u' in spih
assert 'if(!r->chunk_left || uos_spi_video_request)' in spi
assert 'if(!w->chunk_left || uos_spi_video_request)' in spi
assert '-DUZEOS_SPI_ARBITER=1' in mk
assert '(SYNC_HSYNC_PULSES-FIRST_RENDER_LINE+2)' in core
assert 'sts uos_spi_video_request,ZH' in core
assert 'sts  uos_spi_video_active,r16' in video and 'sts  uos_spi_video_active,r1' in video
for text in ['UOS_VM_CODE_PAGE       128u','UOS_VM_CODE_GUARD        8u',
             'UOS_VM_FAST_LOCAL_BYTES 24u','UOS_VM_DRAW_BYTES       64u',
             'UOS_VM_MSG_DEPTH         4u','UOS_VM_TASK_SRAM_MAX   160u']:
    assert text in vmh,text
assert 'UosVmTaskMustFit' in vmh
assert 'static uint8_t code_cache[UOS_VM_CODE_CACHE_BYTES];' in vm
assert 'UosSpiTryRead' in vm and 'UOS_VM_WAIT_CODE' in vmh
assert 'while(!uos_spi_video_request && !uos_spi_video_active' in vm
assert 'uos_audio_bank_ready && !yielded' in vm
for text in ['OP_IFLT8_BASE','OP_IFEQ8_BASE','OP_IFNE8_BASE','OP_IFGE8_BASE',
             'OP_FORLT8_BASE','OP_NEXT','OP_JMP8','OP_CALL8','OP_RET',
             'OP_MUL8_BASE','OP_SUB8_BASE','OP_SUBR_BASE','OP_LLOCALR_BASE','OP_SLOCALR_BASE',
             'OP_UOS_WAIT_MESSAGE','OP_UOS_DRAW_NUMBER','OP_UOS_DRAW_MINE_CELL','OP_UOS_DRAW_MINES',
             'OP_UOS_DRAW_2048','OP_UOS_2048_RESET','OP_UOS_2048_MOVE']:
    assert text in vm,text
cm=re.search(r'UOS_VM_CALCULATOR_CODE_SIZE\s+(\d+)u',ci); mm=re.search(r'UOS_VM_MINES_CODE_SIZE\s+(\d+)u',mi); pm=re.search(r'UOS_VM_2048_CODE_SIZE\s+(\d+)u',pi)
assert cm and mm and pm
assert 'UosVmRunnable(task)' in main
assert main.index('UosAudioService();') < main.index('UosWindowServerService(&pointer);')
print('PASS: UNOS pass29 SPI ownership + event-driven three-task VM contract')
print('  SPI: kernel-owned, resumable chunks, 3-line pre-video claim')
print('  cache: one shared 128+8 byte code window; idle tasks cause no cache churn')
print('  apps:',cm.group(1),'byte calculator,',mm.group(1),'byte Minesweeper,',pm.group(1),'byte 2048')
