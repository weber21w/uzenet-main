"""Exercise the actual title/local loops, including merging pad 2 in solo play."""
import json
from avr_test_utils import *
D=R/'build/play-test';D.mkdir(exist_ok=True)
sym=symbols(R/'build/ZOMBNET.elf')
results=[]
for players in (1,2):
    a,p,log=launch(D/str(players),R/'default/ZOMBNET.UZE')
    try:
        a.command(f'RUN_TO {sym["main"]//2}');a.wait();a.command('STACK_PROBE CLEAR')
        a.command(f'RUN_TO {sym["introscreen"]//2}');a.wait();a.frames(20)
        if players==2:
            a.command('SET_INPUT 0 32 2');a.frames(2)
            a.command('SET_INPUT 0 0 20');a.frames(20)
        a.screenshot(D/f'title-{players}.png')
        a.command('SET_INPUT 0 8 2');a.frames(2)
        a.command('SET_INPUT 0 0 5');a.frames(5)
        # Player record is 81 bytes on AVR; joypad follows the 14-byte prefix.
        before=a.memory('SRAM',sym['world'],162)
        a.command(f'SET_INPUT 0 {16 if players==2 else 0} 30')
        a.command('SET_INPUT 1 128 30');a.frames(12)
        after=a.memory('SRAM',sym['world'],162)
        p0=int.from_bytes(after[14:16],'little')
        p1=int.from_bytes(after[95:97],'little')
        assert (p0,p1)==((128,0) if players==1 else (16,128)),(players,p0,p1)
        assert before!=after
        a.screenshot(D/f'play-{players}.png')
        if players==1:
            # Static mouse packet through the actual serial polling callback.
            # Signed motion is covered by the AVR input fixture separately.
            a.command('SET_INPUT 0 16 20')
            a.command('SET_INPUT 1 33280 20') # mouse signature + left click
            a.frames(6)
            mouse=a.memory('SRAM',sym['world'],17)
            assert int.from_bytes(mouse[14:16],'little')==16|2048,mouse.hex()
            assert mouse[16]&128
            assert a.memory('SRAM',sym['z_mouse_active'],1)==b'\x01'
            a.screenshot(D/'mouse.png')
        stack=a.command('STACK_PROBE')
        gap=stack['minimum_sp']+1-(sym['__bss_end']&65535)
        assert gap>0
        results.append(dict(players=players,pads=[p0,p1],stack_gap=gap))
    finally:close(a,p,log)
(D/'results.json').write_text(json.dumps(results,indent=2)+'\n')
print(json.dumps(results),flush=True)
