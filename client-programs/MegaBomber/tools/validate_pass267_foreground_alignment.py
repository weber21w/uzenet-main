#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
logic=(R/'logic.h').read_text()
vm=(R/'kernel/videoMode3/videoMode3.c').read_text()
gui=(R/'gui.h').read_text()
fdefs=(R/'functiondefs.h').read_text()

# Ground bombs may never be stopped on the 8px half-cell.
assert 'if(((u8)(bomb_x[b]-ARENA_START_X)&1) ||' in logic
assert 'return false;\n   return BombKickBlocked' in logic
assert 'Restore the exposed\n   leading 8x8 edge before snapping back' in logic
# Kick stun grace survives the first 8px advance and clears only on 16x16 alignment.
assert 'No impact stun until this kick reaches the next full 16x16 metatile.' in logic
assert 'bomb_throw_mid[i]==KICK_GRACE_MARK &&' in logic
assert '!(((u8)(bomb_x[i]-ARENA_START_X))&1)' in logic
assert '!(((u8)(bomb_y[i]-ARENA_START_Y))&1)' in logic

# All keyed/aligned foreground maps have an explicit gameplay state gate.
assert 'static unsigned char ForegroundGameplayActive(void)' in vm
assert 'return guistate==0 && (gamestate&2U);' in vm
assert 'static unsigned char foreground_gameplay_active;' in vm
for tok in ('if(!foreground_gameplay_active || !Map1IglooActive())',
            'if(!foreground_gameplay_active || !Map2TreeActive())',
            'if(!foreground_gameplay_active || !Map8HideSeekActive())',
            'if(!foreground_gameplay_active)'):
    assert tok in vm, tok
# Outside gameplay MAP2/3/27 use only one sprite pass and do not apply special occlusion semantics.
assert 'sprite_pass<(foreground_gameplay_active?2U:1U)' in vm
assert 'foreground_gameplay_active &&' in vm and '!front &&' in vm
# The gameplay latch is established once before sprite composition and reused by the post-pass.
assert 'foreground_gameplay_active=ForegroundGameplayActive();' in vm

# STACK_DIAG provides battle-local measurements.
for tok in ('VideoModeDiagReset','VideoModeDiagPeakTiles','VideoModeDiagMissedFrames'):
    assert tok in vm and tok in fdefs
assert 'InitStackWatermark();\n   VideoModeDiagReset();' in logic
assert 'PSTR("R")' in gui and 'PSTR("M")' in gui
assert 'CompPrintNum(11,15,VideoModeDiagPeakTiles())' in gui
assert 'CompPrintNum(15,15,VideoModeDiagMissedFrames())' in gui
print('PASS: moving-bomb alignment/grace, explicit gameplay-only foreground gating, and STACK_DIAG VRAM/missed-frame instrumentation are present')
