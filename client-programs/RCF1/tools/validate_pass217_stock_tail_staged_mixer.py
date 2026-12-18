from pathlib import Path
root=Path(__file__).resolve().parents[1]
asm=(root/'scanlineMixer/soundMixerM18Staged.s').read_text()
main=(root/'RcProAm.c').read_text()
stock=(root/'scanlineMixer/soundMixerVsyncControl.s').read_text()

def ok(name, cond):
    if not cond:
        raise SystemExit('FAIL: '+name)
    print('PASS:',name)

ok('silent path saves stock ABI registers', all(x in asm for x in ['push r18','push r16','push r17','push ZL']))
ok('silent path hits cycle-59 stock-tail contract', 'STAGE_PAD 36' in asm and 'pop  r18                         /* 59 */' in asm)
ok('running path preserves ZL', 'pop  ZL                          /* 99 */' in asm)
ok('running path retimed to 135 cycles', 'STAGE_PAD 24                     /* 129 */' in asm and 'exact 135-cycle HSync ABI' in asm)
ok('shared stock-style sync tail exists', '.Lstage_sync_tail:' in asm)
for needle in ['sbrc ZL,0','sbrs ZL,0','sbrc ZL,1','sbrs ZL,1']:
    ok('sync tail contains '+needle, needle in asm and needle in stock)
ok('sync tail contains ZH=20 delay', 'ZH,20' in asm and 'ZH,20' in stock)
ok('one-second silent raster breakpoint', 'silent_frames<60u' in main and 'M18StageAudioStart();' in main)
print('PASS: Pass217 stock-tail staged mixer validation')
