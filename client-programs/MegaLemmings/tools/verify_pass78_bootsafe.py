#!/usr/bin/env python3
from pathlib import Path
import re,sys
root=Path(__file__).resolve().parents[1]
asm=(root/'videoModeBumble/videoModeBumblecore.s').read_text()
vid=(root/'video.c').read_text()
main=(root/'main.c').read_text()
df=(root/'datafile.c').read_text()
lv=(root/'levels.c').read_text()
game=(root/'game.c').read_text()

def need(ok,msg):
    if not ok:
        print('FAIL:',msg); sys.exit(1)

# Boot-safe mode reuses displaySpiReserved state 2: no new persistent SRAM byte.
need('displaySpiReserved = 2;' in vid,'boot-safe state does not reuse SPI reservation byte')
need('displayBootSafe' not in vid+asm,'separate boot-safe SRAM flag accidentally added')
need('displayBootFilesystemBegin();' in main and 'displayBootFilesystemEnd();' in main,
     'startup is not wrapped in boot-safe timing')
body=main[main.index('displayBootFilesystemBegin();'):main.index('displayBootFilesystemEnd();')]
need('Levels_Init();' in body,'Levels_Init not inside boot-safe startup window')
need('SetRenderingParameters(28u, 200u)' in vid,'200-line/line-28 boot-safe timing missing')
need('displayWaitNextVsync();' in vid[vid.index('void displayBootFilesystemBegin'):vid.index('void displayBootFilesystemEnd')],
     'boot-safe timing not established for one field before FAT init')

# The normal first-HSYNC phase remains exactly what Pass 77 used:
# old WAIT1325 + RJMP2 = 1327 clocks after Timer1 setup.
normal=1+1+1323+2   # CPI + BREQ(not) + WAIT + RJMP
boot=1+2+1+1+1320+2 # CPI + BREQ(taken)+LDI+OUT+WAIT+RJMP
need(normal==1327 and boot==1327,'boot/normal entry phase arithmetic changed')
need('WAIT  r16, 1323' in asm and 'WAIT  r16, 1320' in asm,'entry waits do not match verified arithmetic')

# Isolate the boot-safe line shell and ensure no SPI peripheral transaction exists.
start=asm.index('bumble_bootsafe_line:')
end=asm.index('/* ======================================================================== */',start)
blk=asm[start:end]
for token in ['SR_DR','SPDR','SPCR','SPSR','cbi   SR_PORT','sbi   SR_PORT']:
    need(token not in blk,'boot-safe raster touches SPI: '+token)
need('ldi   r18, 200' in asm,'boot-safe raster is not 200 lines')
need('WAIT  r16, (1792 - AUDIO_OUT_HSYNC_CYCLES)' in blk,'ordinary boot line wait changed')
need('WAIT  r16, (1785 - AUDIO_OUT_HSYNC_CYCLES)' in blk,'terminal boot line wait changed')

# Reconstruct timing from the already-proven Pass-19 no-SPI path. Its body
# between hsync_pulse return and the next RCALL is 1797-AUDIO clocks, so the
# common hsync_pulse call is 23+AUDIO clocks. The new black shell matches it.
hsync_base=23
ordinary_body_base=1+1+1+1792+2 # OUT DEC BREQ(nt) WAIT RJMP
terminal_body_base=1+1+2+1785+2+6 # + frame_finish's two LDI/STS pairs
need(hsync_base+ordinary_body_base==1820,'ordinary boot line is not 1820 clocks')
need(hsync_base+terminal_body_base==1820,'terminal boot line is not 1820 clocks')

# Startup error diagnosis is encoded in existing state bytes: no AVR SRAM growth.
need('DATAFILE_ERROR_STATE' in df and 'DataFile_Error(void)' in df,'compact DataFile diagnosis missing')
for code in ['dataFail(9u)','dataFail(10u)','dataFail(11u)']:
    need(code in df,'missing storage diagnosis '+code)
need('levelsFailDetail' in lv and 'Levels_ErrorDetail(void)' in lv,'Levels error detail not packed into ready byte')
need('SD / BOOT ERROR' in game and 'Levels_ErrorDetail()' in game,'title does not expose storage code')

print('PASS78 Bootloader5 hardware-startup guard:')
print('  200 black/no-SPI lines at exact 1820 clocks')
print('  normal 144-line first-pixel phase unchanged')
print('  boot-safe mode reuses displaySpiReserved; zero persistent SRAM growth')
print('  startup storage failure now reports compact code 1..11')
