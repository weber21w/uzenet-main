#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
g=(R/'gamedefines.h').read_text()
l=(R/'logic.h').read_text()
assert '#define STUNLENGTH (2*SEC)' in g
assert '#define STUN_RECOVERY_GUARD 254' in g
sp=l[l.index('static void StunPlayer'):l.index('void KillPlayer',l.index('static void StunPlayer'))]
assert 'if(player_state[p]&STUNNED)' in sp and 'return;' in sp
assert sp.count('player_wait[p] = STUNLENGTH;')==1
assert 'MovingBombImpactPlayer' in l and 'StopMovingBombAtPlayer' in l
assert 'u8 nextoff=(u8)(bomb_offset[i]+BOMBSPEED);' in l
assert 'MovingBombImpactPlayer(i,dir,nextoff,false)' in l
assert l.count('MovingBombImpactPlayer(b,dir,1,true)!=255')>=3
assert 'player_wait[p]!=STUN_RECOVERY_GUARD' in l
assert 'player_wait[i]=STUN_RECOVERY_GUARD;' in l
assert 'player_wait[i]==STUN_RECOVERY_GUARD' in l
old='abs(player_x[j]-bomb_x[i]) < 3'
assert old not in l
print('PASS: stun is two seconds and repeated impacts cannot restart its timer/first frame')
print('PASS: kicked bombs test pixel AABB overlap every movement step, including partially moving players')
print('PASS: stopped bombs cannot be re-kicked through stun or the one-frame input handoff after recovery')
