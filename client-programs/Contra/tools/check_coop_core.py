"""Host regressions for two seats, pickups, bridges and a full Jungle clear."""
import ctypes as C,hashlib,json,subprocess
from pathlib import Path
from gameplay_types import Game,Bullet,Enemy
R=Path(__file__).resolve().parents[1];O=R/'build/jungle'
target=O/'coop-host.so'
subprocess.run(['cc','-std=c99','-shared','-fPIC','-O2','-Wall','-Wextra','-Werror','-DJUNGLE_HOST','-I'+str(R/'src'),'-I'+str(O),str(R/'src/gameplay.c'),'-o',str(target)],check=True)
lib=C.CDLL(str(target));g=Game.in_dll(lib,'jungle_game');lib.JungleGameTickPair.argtypes=[C.c_uint8,C.c_uint8]
def tick(a=0,b=0,n=1):
    for _ in range(n):lib.JungleGameTickPair(a,b)
def start():lib.JungleGameStart(2);tick(n=120)
start();tick(1,2,n=16)
assert (g.player.x,g.player2.x)==(64,64)
tick(64,64);assert g.shots==2 and g.bullets[0].active and g.bullets[5].active
assert g.bullets[0].vx==768 and g.bullets[5].vx==-768
# Per-seat spread capacity, angles and automatic fire do not borrow enemy slots.
start();g.player.weapon=g.player2.weapon=3;tick(64,64)
assert g.shots==10 and all(b.active for b in g.bullets[:10]) and not any(b.active for b in g.bullets[10:])
assert len({(b.vx,b.vy) for b in g.bullets[:5]})==5
start();g.player.weapon=1;tick(64,0,n=25);assert g.shots==3
start();g.player.weapon=4;tick(64);assert g.bullets[0].active==5 and g.bullets[0].vx==1024
# Hostile damage and remaining lives are independent.
start();g.player.invincible=0;g.player2.invincible=0
b=g.bullets[10];b.active=2;b.x=g.player2.x;b.y=g.player2.y-8
tick();assert not g.player.state and g.player2.state==1
tick(n=200);assert g.lives==2 and g.lives2==1 and not g.player2.state
# Dropped pickups select their collecting player rather than a global weapon.
start();e=g.enemies[0];e.state=1;e.attributes=144|3;e.turns=1;e.timer=200;e.x=g.player2.x;e.y=g.player2.y
tick();assert g.player.weapon==0 and g.player2.weapon==3 and e.state==0
# Switching away from M clears its burst delay and rapid upgrade. Collecting
# M again preserves both; looking down in water freezes the M fire timer.
start();g.player2.weapon=1;g.player2.rapid=1;g.player2.reload=96
e=g.enemies[0];e.state=1;e.attributes=144|3;e.turns=1;e.x=g.player2.x;e.y=g.player2.y
tick(0,64);assert (g.player2.weapon,g.player2.rapid,g.player2.reload)==(3,0,0)
tick();tick(0,64);assert g.shots==5
start();g.player2.weapon=1;g.player2.rapid=1;g.player2.reload=48
e=g.enemies[0];e.state=1;e.attributes=144|1;e.turns=1;e.x=g.player2.x;e.y=g.player2.y
tick(0,64);assert (g.player2.weapon,g.player2.rapid,g.player2.reload)==(1,1,49)
start();g.player.weapon=1;g.player.reload=48;g.player.water=0x17;g.player.x=38;g.player.y=212
tick(68);assert g.player.reload==48 and not g.shots
tick(4);assert g.player.reload==48
# A bridge only removes cells after their individual delayed collapse.
start();before=lib.JungleCollision(784,116);assert before
g.bridge_started[0]=6;tick(n=5);assert lib.JungleCollision(784,116)==before
tick();assert lib.JungleCollision(784,116)==0 and lib.JungleCollision(816,116)==before
tick(n=55);assert lib.JungleCollision(816,116)==before
tick();assert lib.JungleCollision(816,116)==0
# Required boss actors reclaim obsolete background slots even under a full pool.
start();g.camera=3072;g.player.x=3200;g.player2.x=3220;g.extra_event=7;g.event=3;g.sniper_event=7;g.gun_event=5;g.turret_event=3
for e in g.enemies:e.state=3;e.x=2500;e.attributes=32
tick(n=2);assert sorted(e.attributes&176 for e in g.enemies if e.state==1)==[160,160,176]
# Replay physical pad pairs from spawn to the shared exit; no state edits during play.
route=json.loads((O/'jungle-coop-route.json').read_text())
start()
for pair in route:tick(*pair)
for _ in range(600):
    if g.boss_phase==9:break
    tick(1,1)  # ignored: the game walks both players into the tunnel
assert g.boss_phase==9 and g.reached_end and g.camera==3072
assert g.player.state!=2 and g.player2.state!=2
cleared=dict(ticks=g.ticks,deaths=g.deaths,kills=g.kills,lives=[g.lives,g.lives2],players=[g.player.x,g.player2.x])
tick(16);assert g.boss_phase==0 and g.camera==0 and g.players==2
report=dict(passed=True,full_jungle_clear=cleared,controller_frames=len(route)+120,
    route_sha256=hashlib.sha256((O/'jungle-coop-route.json').read_bytes()).hexdigest(),
    coverage=['separate input','rifle ownership','two five-shot spreads','machine auto-fire','laser velocity',
    'separate deaths and lives','per-player pickups','delayed bridge collision','boss slot reservation','boss exit and retry'],full_nes_parity=False)
(O/'coop-core-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
