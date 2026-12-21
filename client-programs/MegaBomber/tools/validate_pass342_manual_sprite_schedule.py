#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
main=(root/'main.c').read_text()
vm=(root/'kernel/videoMode3/videoMode3.c').read_text()
gd=(root/'gamedefines.h').read_text()
vmh=(root/'kernel/videoMode3/videoMode3.h').read_text()

# Fresh-wait must discard a possibly stale boundary before accepting another.
a=main.index('static void WaitFreshVsync(void)')
b=main.index('int main()',a)
fresh=main[a:b]
first_clear=fresh.index('ClearVsyncFlag();')
wait=fresh.index('while(!GetVsyncFlag()){}')
second_clear=fresh.index('ClearVsyncFlag();',first_clear+1)
assert first_clear < wait < second_clear
assert 'WaitVsync(' not in fresh

# GUI/blocking code begins each loop with automatic VSync ownership restored.
top=main.index('GAME_TOP:')
logic=main.index('Logic();',top)
manual=main.index('manual_sprite_processing=1;',logic)
render=main.index('Render();',manual)
special=main.index('LevelSpecial();',render)
process=main.index('ProcessSprites();',special)
freshwait=main.index('WaitFreshVsync();',process)
assert main.index('manual_sprite_processing=0;',top) < main.index('Input();',top)
assert logic < manual < render < special < process < freshwait
assert 'WaitVsync(1);' not in main[logic:process]

# VSync continues to own menu/blocking-screen composition but cannot re-enter
# ProcessSprites while foreground gameplay composition is active.
vsv=vm.index('void VideoModeVsync()')
vsend=len(vm)
vbody=vm[vsv:vsend]
assert '!manual_sprite_processing' in vbody
assert 'ProcessSprites();' in vbody
assert 'extern unsigned char manual_sprite_processing;' in vm

# Retire the old ineffective TICK_ENDED/TICK_MISSED feedback mechanism.
assert 'tick_tracker' not in gd
assert 'TICK_ENDED' not in gd and 'TICK_MISSED' not in gd
assert 'tick_tracker' not in vm
assert 'void ProcessSprites(void);' in vmh

print('PASS: gameplay manually composites sprites immediately after Logic/Render/LevelSpecial; stale VSyncs are discarded and GUI paths retain automatic composition')
