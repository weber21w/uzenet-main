"""Validate native Jungle gameplay, physical controls and 60/30 timing in CUzeBox."""
import argparse,csv,ctypes as C,hashlib,json,os,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from streaming_oracle import background
from gameplay_types import Game
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/jungle'

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--soak-frames',type=int,default=1800)
    args=parser.parse_args()
    (OUT/'checks.json').unlink(missing_ok=True)
    dest=OUT/'gameplay-emulator';dest.mkdir(exist_ok=True)
    shutil.copy2(ROOT/'build/jungle/direct/CONTRA.UZE',dest/'CONTRA.UZE')
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (dest/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nResidentBootloader=1\nSpiRamPagesMode=3\n')
    symbols={f[-1]:int(f[0],16) for l in (OUT/'CONTRA.sym').read_text().splitlines() if len(f:=l.split())==3}
    emulator=Path(os.environ.get('CUZEBOX',str(ROOT.parents[2]/'tools/CUzeboxEX/cuzebox')))
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy')
    with (dest/'log.txt').open('w') as log:
        proc=subprocess.Popen([str(emulator),'--headless','--paused','--unthrottled','--api-port',str(port),'--data-dir',str(dest/'user-data'),str(dest/'CONTRA.UZE')],cwd=dest,env=env,stdout=log,stderr=log)
        try:
            deadline=time.monotonic()+15
            while time.monotonic()<deadline:
                try:a=Api(port);break
                except OSError:
                    if proc.poll() is not None:raise RuntimeError((dest/'log.txt').read_text())
                    time.sleep(.1)
            else:raise TimeoutError('CUzeBox API startup')
            def read(name,n=1):return int.from_bytes(a.memory('SRAM',symbols[name],n),'little')
            def write(name,value):a.command(f'WRITE_MEM SRAM {symbols[name]&4095} {value}')
            def goto(name):a.command('STEP_INTO');a.command(f'RUN_TO {symbols[name]//2}');a.wait()
            def game():return Game.from_buffer_copy(a.memory('SRAM',symbols['jungle_game'],C.sizeof(Game)))
            def put(g):
                # These legacy encounter fixtures isolate guns/snipers/turrets.
                g.extra_event=10
                a.command(f'WRITE_MEM SRAM {symbols["jungle_game"]&4095} '+' '.join(map(str,bytes(g))))
            def input_pad(nes):
                uzebox=sum(v for bit,v in enumerate((128,64,32,16,8,4,1,256)) if nes&(1<<bit))
                a.command(f'SET_INPUT 0 {uzebox} 65535')
            def tick(nes=0,n=1):
                input_pad(nes)
                for _ in range(n):goto('JungleLogicDone')
                return game()
            def restart():
                tick(32,2);input_pad(0);a.frames(125);goto('JungleLogicDone')
                assert game().player.x==48 and game().player.y==100,('restart',game().player.x,game().player.y,read('runtime_mode'),game().old_pad,game().ticks,game().paused)
            def counters():
                return {n:read(n,2) for n in ('jungle_fields','jungle_logic_ticks','jungle_presented','jungle_late_draws')}
            a.command('LOAD_ROM WAIT '+str(dest/'CONTRA.UZE'));a.frames(900)
            assert read('jungle_error')==0 and read('video_ready')==1
            assert a.command('MEM_SIZE SPIRAM')['size']==131072
            input_pad(16);a.frames(2);input_pad(0);a.frames(125)
            goto('JungleLogicDone')
            state=game();assert (state.player.x,state.player.y,state.player.fraction)==(48,100,208)
            # The real AVR and the physical controller path must match the
            # independent unmodified-NES player trace, one field at a time.
            rows=[{k:int(v) for k,v in row.items()} for row in csv.DictReader((OUT/'gameplay-reference/trace.csv').open())]
            for i,row in enumerate(rows[1:]):
                g=tick(row['pad'])
                for name in ('x','y','vy','fraction','jump','edge'):
                    expected=row[name]+(row['scroll'] if name=='x' else 0)
                    assert getattr(g.player,name)==expected,('AVR/NES trace',i,name,getattr(g.player,name),expected)
            print(f'AVR player matches {len(rows)-1} US NES logic frames through physical input',flush=True)
            # Pause freezes game state while field/audio/logic service continue.
            g=tick(16);assert g.paused
            frozen=g.ticks;before=counters();tick(1,30);after=counters()
            assert game().ticks==frozen and after['jungle_logic_ticks']-before['jungle_logic_ticks']==30
            tick(16);assert not game().paused
            restart()
            # Deliberately reduce drawing to 7.5 Hz and verify every movement.
            write('jungle_draw_period',8);tick(0,20)
            before=counters();x=game().player.x;tick(1,60);after=counters()
            delta={k:(after[k]-before[k])&65535 for k in before}
            assert delta['jungle_fields']==delta['jungle_logic_ticks']==60
            assert game().player.x-x==60 and 7<=delta['jungle_presented']<=8,delta
            write('jungle_draw_period',2)
            split=dict(fields=60,logic_ticks=60,draws=delta['jungle_presented'],nes_pixels_moved=60)
            print('60 Hz movement remains exact with 7.5 Hz drawing',flush=True)
            # Original scripted triggers create soldiers as the camera advances.
            restart();tick(1,115);g=game()
            assert g.camera>=16 and g.event>=1 and any(e.state for e in g.enemies)
            a.frames(4);a.screenshot(dest/'soldier.png')
            print('Jungle scroll trigger spawned the first original soldier',flush=True)
            # Controlled combat fixture exercises the actual controller/fire,
            # movement and damage paths without waiting for random encounters.
            restart();g=game();g.camera=48;g.event=3;g.player.x=176;g.player.invincible=0
            e=g.enemies[0];e.x=214;e.y=100;e.vx=-256;e.state=1
            put(g);g=tick(64,12)
            assert g.shots==1 and g.kills==1 and g.enemies[0].state==2,('Rifle hit',g.shots,g.kills,g.enemies[0].state)
            g=tick(64,8);assert g.shots==1,'Held standard rifle auto-fired'
            tick(0);tick(64);assert game().shots==2
            a.frames(4);a.screenshot(dest/'rifle.png')
            # Crouch/directional fire and four-shot cap without live enemies.
            restart();g=game();g.player.invincible=255;put(g)
            tick(4);g=tick(68)
            assert g.player.aim==4 and any(b.active and b.y>g.player.y for b in g.bullets)
            restart();g=tick(72)
            b=next(b for b in g.bullets if b.active)
            assert b.vx==0 and b.vy==-768 and b.y<g.player.y
            restart()
            for _ in range(4):tick(0);tick(64)
            g=game();assert g.shots==4 and sum(b.active for b in g.bullets)==4
            tick(0);tick(64);assert game().shots==4
            # Actual AVR pickup transitions must not transfer an M burst delay
            # to another weapon, reset a repeated M pickup, or advance in a dive.
            restart();g=game();g.player.weapon=1;g.player.rapid=1;g.player.reload=96
            e=g.enemies[0];e.state=1;e.attributes=147;e.turns=1;e.x=g.player.x;e.y=g.player.y
            put(g);g=tick(64)
            assert (g.player.weapon,g.player.rapid,g.player.reload)==(3,0,0)
            tick(0);g=tick(64);assert g.shots==5
            restart();g=game();g.player.weapon=1;g.player.rapid=1;g.player.reload=48
            e=g.enemies[0];e.state=1;e.attributes=145;e.turns=1;e.x=g.player.x;e.y=g.player.y
            put(g);g=tick(64)
            assert (g.player.weapon,g.player.rapid,g.player.reload)==(1,1,49)
            restart();g=game();g.player.weapon=1;g.player.reload=48;g.player.water=0x17;g.player.x=38;g.player.y=212
            put(g);g=tick(68);assert g.player.reload==48 and not g.shots
            g=tick(4);assert g.player.reload==48
            # Contact death and respawn are part of the running simulation.
            restart();g=game();g.player.invincible=0
            e=g.enemies[0];e.x=g.player.x+2;e.y=g.player.y;e.vx=-256;e.state=1
            put(g);g=tick(0);assert g.player.state==1 and g.deaths==1
            for _ in range(20):
                g=tick(0,10)
                if not g.player.state:break
            assert g.player.state==0 and g.lives==1 and g.player.invincible>0
            a.frames(4);a.screenshot(dest/'respawn.png')
            # Compare visible pixels, including clipped metasprites,
            # against an independent packed-pixel host composition.
            payload=(OUT/'JUNGLE.DAT').read_bytes();assets=json.loads((OUT/'assets.json').read_text())['sprites']
            def oracle():
                goto('JungleComposeStart');goto('JunglePresented')
                n=read('jungle_object_count');objs=a.memory('SRAM',symbols['objects'],n*5)
                offsets=a.memory('SRAM',symbols['object_offsets'],32)
                expected=background(a,symbols,(OUT/'LEVEL.4BPP').read_bytes())
                for i in range(n):
                    x,y,w,h,pose=objs[i*5:i*5+5]
                    d=assets[pose];src=payload[d['address']:d['address']+d['bytes']]
                    for row in range(h):
                        for col in range(w):
                            v=src[int.from_bytes(offsets[i*2:i*2+2],'little')-d['offset']+row*(d['width']//2)+col];at=(y+row)*256+x+col
                            if v&240:expected[at]=(expected[at]&15)|(v&240)
                            if v&15:expected[at]=(expected[at]&240)|(v&15)
                # Off-frame projectile snapshot is retained across scene flips.
                count=read('projectile_count');points=a.memory('SRAM',symbols['projectile_points'],count*3)
                view=read('front_camera_world',2)//4
                for i in range(count):
                    x=int.from_bytes(points[i*3:i*3+2],'little');y=points[i*3+2]
                    if 0<=x-view<64:expected[y*256+view%192+x-view]=0
                base=(read('video_bank')<<16)|(read('video_high')<<8)
                actual=a.memory('SPIRAM',base,28672)
                xbyte=read('video_xbyte')
                for y in range(112):
                    assert actual[y*256+xbyte:y*256+xbyte+64]==expected[y*256+xbyte:y*256+xbyte+64],('Gameplay composition',y)
                return n
            scenes=[oracle()]
            tick(128,12);scenes.append(oracle());tick(0,60);scenes.append(oracle())
            # Freeze two rendering fixtures while the 60 Hz callback continues:
            # a partially cropped actor above the picture, then both byte edges
            # of the full stage on the same row (a 256-byte restore span).
            restart();g=game();g.paused=1;g.player.invincible=0;g.player.y=20;put(g)
            scenes.append(oracle())
            assert int.from_bytes(a.memory('SRAM',symbols['object_offsets'],2),'little')>0
            g=game();g.camera=768;g.player.x=998;g.player.y=100
            for i,x in enumerate((0,1023)):
                b=g.bullets[i];b.active=1;b.x=x;b.y=100
            put(g);scenes.append(oracle())
            # A stationary sprite's surviving left-clipped bytes are already
            # present in each buffer. Panning must preserve the exact picture
            # without restoring that unchanged portion of the sprite.
            restart();g=game();g.paused=1;g.player.invincible=0
            g.player.x=200;g.player.y=100;g.camera=188
            for e in g.enemies:C.memset(C.addressof(e),0,C.sizeof(e))
            put(g);oracle();oracle()
            retained=[]
            for camera in (192,196,200,204,208):
                g=game();g.camera=camera;put(g)
                for _ in range(2):
                    n=oracle();assert n,'Clipping regression requires a visible sprite'
                    scenes.append(n);retained.append(read('jungle_last_restore_bytes',2))
            assert not any(retained),('Stationary left-edge sprite redrawn',retained)
            print('Stationary left-clipped sprites remain pixel-exact without restoration',flush=True)
            # Active eight-actor/four-projectile stress fixture: real gameplay
            # updates run at 60 Hz while composition targets two fields.
            restart();g=game();g.player.invincible=255;g.camera=64;g.player.x=192;g.event=3
            for i,e in enumerate(g.enemies):
                e.state=1;e.x=224+i*10;e.y=100;e.vx=0;e.vy=0
            put(g)
            for _ in range(4):tick(8);tick(72)
            a.frames(8);scenes.append(oracle())
            assert sum(e.state==1 for e in game().enemies)==7
            before=counters();tick(0,120);after=counters()
            active={k:(after[k]-before[k])&65535 for k in before}
            assert active['jungle_logic_ticks']==120 and active['jungle_fields']==120
            assert 59<=active['jungle_presented']<=61 and active['jungle_late_draws']==0,active
            print('Eight active actors hold 30 Hz drawing with 60 Hz gameplay',flush=True)
            # A real scroll trigger loads the first stationary sniper. Its
            # native 64-field warmup then produces an aimed hostile shot.
            restart();g=game();g.camera=79;g.player.x=207;g.player.barrier=255;g.event=3
            put(g);tick(0,12);assert not read('jungle_loading')
            tick(1);g=tick(0)
            sniper=next(e for e in g.enemies if e.state and e.attributes&128)
            assert g.sniper_event==1 and (sniper.x,sniper.y,sniper.frame)==(320,196,3)
            g=tick(0,66)
            assert any(b.active==2 and b.vx<0 and b.vy<0 for b in g.bullets),[(e.timer,e.turns) for e in g.enemies if e.state]
            a.frames(4);a.screenshot(dest/'sniper-fire.png');scenes.append(oracle())
            # Hiding disables hits, exposure enables them, with the same
            # physical B-edge/rifle path used by ordinary gameplay.
            def sniper_fixture(hidden):
                restart();g=game();g.camera=64;g.player.x=192;g.player.barrier=255
                g.event=3;g.sniper_event=7
                put(g);tick(0,12);assert not read('jungle_loading');g=game()
                e=g.enemies[0];e.x=230;e.y=100;e.vx=-256;e.state=1
                e.attributes=129 if hidden else 192;e.turns=1 if hidden else 2
                e.frame=0 if hidden else 3;e.timer=48 if hidden else 64;e.xf=3
                put(g)
            sniper_fixture(True);g=tick(64,12)
            assert g.kills==0 and g.enemies[0].state==1,'Hidden sniper took damage'
            scenes.append(oracle())
            sniper_fixture(False);g=tick(64,12)
            assert g.kills==1 and g.enemies[0].state==2,'Exposed sniper survived rifle hit'
            scenes.append(oracle())
            # Enemy fire can kill, respects spawn invincibility and passes
            # above a prone player. Hostile bullets never hit other enemies.
            for mode in ('standing','invincible','prone'):
                restart();g=game();g.player.invincible=255 if mode=='invincible' else 0
                b=g.bullets[10];b.active=2;b.x=g.player.x+4;b.y=g.player.y-10;b.vx=-256
                put(g);g=tick(4 if mode=='prone' else 0)
                assert bool(g.player.state)==(mode=='standing'),('Enemy shot collision',mode)
            # Seven live stationary actors can fire while all four player
            # slots are occupied; the actor cap and 60/30 clocks still hold.
            restart();g=game();g.camera=64;g.player.x=192;g.player.barrier=255
            g.event=3;g.sniper_event=7
            put(g);tick(0,12);assert not read('jungle_loading');g=game()
            for i,e in enumerate(g.enemies):
                e.state=1;e.x=224+i*10;e.y=100;e.vx=-256
                e.attributes=192;e.turns=2;e.frame=3;e.timer=1;e.xf=3
            for b in g.bullets[:4]:b.active=1;b.x=192;b.y=70;b.vy=-768
            put(g);g=tick(0)
            assert sum(b.active==2 for b in g.bullets)==4 and sum(b.active==1 for b in g.bullets)==4
            scenes.append(oracle());a.frames(4);a.screenshot(dest/'sniper-stress.png')
            before=counters();sd=a.command('SD_STATUS')['card']['cs_change_cycle']
            tick(0,120);after=counters()
            sniper_timing={k:(after[k]-before[k])&65535 for k in before}
            assert sniper_timing['jungle_fields']==sniper_timing['jungle_logic_ticks']==120
            assert 59<=sniper_timing['jungle_presented']<=61 and sniper_timing['jungle_late_draws']==0,sniper_timing
            assert sum(e.state==1 for e in game().enemies)==7
            assert a.command('SD_STATUS')['card']['cs_change_cycle']==sd
            print('Scripted snipers, hiding, hostile-shot damage and seven-sniper timing passed',flush=True)
            # A paused setup lets a large debug camera jump finish before a
            # real movement field crosses the first rotating-gun trigger.
            restart();g=game();g.camera=1023;g.paused=1;g.player.x=1151;g.player.y=48
            g.player.jump=0x21;g.player.vy=-35;g.player.invincible=255
            g.event=3;g.sniper_event=7;g.gun_event=0;put(g)
            a.frames(4);goto('JunglePresented');goto('JunglePresented')
            assert not read('jungle_loading')
            tick(16);g=tick(0) # the initializer runs one field later
            gun=next(e for e in g.enemies if e.state and e.attributes&32)
            assert g.gun_event==1 and (gun.x,gun.y,gun.vy,gun.xf)==(1264,160,8,6)
            g=tick(0,35)
            assert any(e.state==1 and e.attributes&32 and e.attributes&64 for e in g.enemies)
            scenes.append(oracle());a.frames(4);a.screenshot(dest/'gun-open.png')
            # Closed doors reject damage. An open gun requires eight rifle
            # hits; its rock patch must persist after its old death duration.
            def gun_fixture(exposed):
                restart();g=game();g.camera=64;g.player.x=192;g.player.barrier=255
                g.event=3;g.sniper_event=7;g.gun_event=5
                put(g);tick(0,12);assert not read('jungle_loading');g=game()
                e=g.enemies[0];e.state=1;e.x=230;e.y=100;e.vy=8;e.xf=6
                e.attributes=96 if exposed else 32;e.turns=3 if exposed else 1
                e.timer=255 if exposed else 0;e.frame=5 if exposed else 3;e.vx=3 if exposed else 0
                put(g)
            gun_fixture(False);g=tick(64,12)
            assert g.enemies[0].vy==8 and g.kills==0,'Closed gun took damage'
            scenes.append(oracle())
            gun_fixture(True)
            for hit in range(1,9):
                tick(0);g=tick(64,12)
                assert g.enemies[0].vy==8-hit,('Gun health',hit,g.enemies[0].vy)
                assert g.kills==int(hit==8)
            assert g.enemies[0].state==3 and g.enemies[0].frame==22
            tick(0,60);assert game().enemies[0].state==3
            scenes.append(oracle());a.frames(4);a.screenshot(dest/'gun-destroyed.png')
            # The player and mobile enemies must cover opaque background
            # patches, including the remaining rock after a gun is destroyed.
            g=game();g.paused=1;g.player.x=230;g.player.invincible=0;put(g)
            scenes.append(oracle())
            order=a.memory('SRAM',symbols['objects'],read('jungle_object_count')*5)
            assert order[4]>=76 and order[9]<76,'Gun covered a mobile actor'
            # Seven guns spread over the picture stress every restored row,
            # the new background priority and the independent bullet pools.
            gun_fixture(True);g=game();gun_setup_late=read('jungle_late_draws',2)
            for i,e in enumerate(g.enemies):
                e.state=1;e.x=200+i*16;e.y=44+i*24;e.vy=8;e.vx=3
                e.attributes=96;e.turns=4;e.frame=5;e.xf=6;e.yf=3;e.timer=1
            for b in g.bullets[:4]:b.active=1;b.x=192;b.y=70;b.vy=-768
            put(g);g=tick(0)
            assert sum(b.active==2 for b in g.bullets)==4 and sum(b.active==1 for b in g.bullets)==4
            scenes.append(oracle());a.frames(4);a.screenshot(dest/'gun-stress.png')
            gun_setup_late=(read('jungle_late_draws',2)-gun_setup_late)&65535
            before=counters();sd=a.command('SD_STATUS')['card']['cs_change_cycle']
            tick(0,360);after=counters()
            gun_timing={k:(after[k]-before[k])&65535 for k in before}
            assert gun_timing['jungle_fields']==gun_timing['jungle_logic_ticks']==360
            assert 179<=gun_timing['jungle_presented']<=181 and gun_timing['jungle_late_draws']==0,gun_timing
            assert sum(e.state==1 for e in game().enemies)==7
            assert a.command('SD_STATUS')['card']['cs_change_cycle']==sd
            # Check both buffer histories after repeated cached frames, sprite
            # overlaps, shots and gun rotations, not only the first picture.
            for _ in range(3):tick(0,120);scenes.append(oracle())
            print('Rotating-gun trigger, eight-hit health, persistent rock and seven-gun timing passed',flush=True)
            # The red turret starts to rise on the field after its initializer.
            restart();g=game();g.camera=1823;g.paused=1;g.player.x=1951;g.player.y=48
            g.player.jump=0x21;g.player.vy=-35;g.player.invincible=255
            g.event=3;g.sniper_event=7;g.gun_event=5;put(g)
            a.frames(4);goto('JunglePresented');goto('JunglePresented')
            assert not read('jungle_loading')
            tick(16);g=tick(0) # the initializer runs one field later
            turret=next(e for e in g.enemies if e.state and e.attributes&16)
            assert g.turret_event==1 and (turret.x,turret.y,turret.vy,turret.xf,turret.turns)==(2064,160,8,6,1)
            g=tick(0);assert next(e for e in g.enemies if e.attributes&16).turns==2
            g=tick(0,13);turret=next(e for e in g.enemies if e.attributes&16)
            assert turret.turns==3 and turret.frame==17 and turret.attributes&64
            scenes.append(oracle());a.frames(4);a.screenshot(dest/'turret-emerged.png')
            def turret_fixture(style=0,exposed=True):
                gun_fixture(True);g=game();g.turret_event=3
                e=g.enemies[0];e.attributes=16|style|(64 if exposed else 0)
                e.frame=17 if exposed else 22+style;e.turns=3 if exposed else 1
                e.vx=516 if exposed else 0;e.xf=6;e.yf=200 if exposed else 0
                e.timer=255 if exposed else 0;put(g)
            turret_fixture(exposed=False);g=tick(64,8)
            assert g.enemies[0].vy==8 and not g.kills,'Submerged red turret took damage'
            for style in range(2):
                turret_fixture(style)
                for hit in range(1,9):
                    tick(0);g=tick(64,12)
                    assert g.enemies[0].vy==8-hit and g.kills==int(hit==8),('Turret health',style,hit)
                assert g.enemies[0].state==3 and g.enemies[0].frame==22+style
                tick(0,32);assert game().enemies[0].state==3
                scenes.append(oracle());a.frames(4);a.screenshot(dest/f'turret-destroyed-{style}.png')
            for position in ('left','up-left','right','below'):
                turret_fixture();g=game();e=g.enemies[0];e.timer=16;e.yf=1
                if position=='right':e.x=160
                if position=='below':e.y=60
                if position=='up-left':e.xf=8;e.frame=19
                put(g);g=tick(0);shots=[b for b in g.bullets if b.active==2]
                if position in ('right','below'):assert not shots,('Turret fired out of range',position)
                else:
                    assert len(shots)==1
                    expected=(-413,0) if position=='left' else (-208,-358)
                    assert (shots[0].vx,shots[0].vy)==expected,('Turret velocity',position)
            turret_fixture(1);g=game();g.enemies[0].x=110;put(g)
            g=tick(0);assert g.enemies[0].turns==4 and not g.enemies[0].attributes&64
            g=tick(0,9);assert g.enemies[0].state==0 and g.kills==0
            scenes.append(oracle())
            # Three background turrets plus four snipers share the seven
            # actor slots while both four-shot pools are occupied.
            turret_fixture();g=game();mixed_setup_late=read('jungle_late_draws',2)
            for i,e in enumerate(g.enemies):
                e.state=1
                if i<3:
                    e.x=224+i*20;e.y=84+i*40;e.attributes=80|(i!=0)
                    e.vy=8;e.vx=516;e.xf=6+i;e.yf=1;e.turns=3;e.frame=17+i;e.timer=1
                else:
                    e.x=268+(i-3)*12;e.y=100;e.attributes=192;e.vx=-256;e.vy=0
                    e.xf=3;e.yf=0;e.turns=2;e.frame=3;e.timer=1
            for b in g.bullets[:4]:b.active=1;b.x=192;b.y=70;b.vy=-768
            put(g);g=tick(0)
            assert sum(b.active==2 for b in g.bullets)==4 and sum(b.active==1 for b in g.bullets)==4
            scenes.append(oracle());a.frames(4);a.screenshot(dest/'turret-mixed-stress.png')
            mixed_setup_late=(read('jungle_late_draws',2)-mixed_setup_late)&65535
            before=counters();sd=a.command('SD_STATUS')['card']['cs_change_cycle']
            tick(0,360);after=counters()
            turret_timing={k:(after[k]-before[k])&65535 for k in before}
            assert turret_timing['jungle_fields']==turret_timing['jungle_logic_ticks']==360
            assert 179<=turret_timing['jungle_presented']<=181 and turret_timing['jungle_late_draws']==0,turret_timing
            assert sum(e.state==1 for e in game().enemies)==7
            assert a.command('SD_STATUS')['card']['cs_change_cycle']==sd
            for _ in range(2):scenes.append(oracle())
            print('Red-turret triggers, emergence, eight-hit health, firing range, retraction and mixed 60/30 timing passed',flush=True)
            # Stack guard plus extended physical-controller traversal, exercising
            # water/ledges, scripted and generated soldiers, deaths and restarts.
            memory=json.loads((OUT/'build.json').read_text());start=256+memory['sram_bytes'];end=0x1000
            for addr in range(start,end,128):a.command(f'WRITE_MEM SRAM {addr&4095} '+' '.join(['165']*min(128,end-addr)))
            restart();before=counters();cycles=a.command('SD_STATUS')['cpu_cycle']
            max_camera=0;total_deaths=0
            for done in range(0,args.soak_frames,30):
                # Pulse A/B independently; ordinary play, never modify state.
                input_pad(1|64|(128 if (done//30)%3==0 else 0));a.frames(min(15,args.soak_frames-done))
                if args.soak_frames-done>15:input_pad(1);a.frames(min(15,args.soak_frames-done-15))
                g=game();max_camera=max(max_camera,g.camera);total_deaths=max(total_deaths,g.deaths)
                if g.player.state==2:input_pad(32);a.frames(2)
                assert read('video_misses')==read('audio_underruns')==read('pcm_underruns')==0
                if done%300==0:print(f'Gameplay soak {done}/{args.soak_frames}',flush=True)
            after=counters();cycles=a.command('SD_STATUS')['cpu_cycle']-cycles
            soak={k:(after[k]-before[k])&65535 for k in before}
            assert soak['jungle_fields']==soak['jungle_logic_ticks']
            assert soak['jungle_late_draws']==0,soak
            soak.update(logic_hz=soak['jungle_logic_ticks']*28636360/cycles,max_camera_nes=max_camera,deaths_observed=total_deaths)
            a.screenshot(dest/'gameplay.png')
            guard=a.memory('SRAM',start,end-start)
            untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
            assert untouched>=128,('Stack margin',untouched)
            report=dict(passed=True,uze_sha256=hashlib.sha256((dest/'CONTRA.UZE').read_bytes()).hexdigest(),spiram_bytes=131072,
                        nes_reference_frames=len(rows)-1,gameplay_composition_scenes=scenes,retained_left_clip_restore_bytes=retained,
                        controls=['movement','jump','crouch','directional rifle','pause/resume','restart'],
                        combat=['original soldier trigger','rifle hit','four-shot cap','M weapon switch','repeat M pickup','submerged M timer','contact death','respawn invincibility'],
                        logic_render_separation=split,eight_actor_gameplay=active,seven_sniper_gameplay=sniper_timing,seven_gun_gameplay=gun_timing,
                        gun_checks=['scroll trigger','opening','closed immunity','eight rifle hits','persistent destroyed rock','mobile sprite priority','four player plus four hostile bullets','no SD reads'],
                        seven_gun_debug_setup_late_draws=gun_setup_late,
                        mixed_turret_gameplay=turret_timing,mixed_turret_debug_setup_late_draws=mixed_setup_late,
                        turret_checks=['scroll trigger and activation order','emergence','submerged immunity','eight rifle hits','both destruction backgrounds','left/up-left shots','right/below firing exclusion','retraction','three turrets plus four snipers','independent projectile pools','no SD reads'],
                        sniper_checks=['scroll trigger','aimed enemy fire','hiding immunity','rifle kill','hostile bullet death','invincibility','prone dodge','four player plus four hostile bullets','no SD reads'],soak=soak,
                        stack_guard_untouched=untouched,total_late_draws=read('jungle_late_draws',2),video_misses=read('video_misses'),audio_underruns=read('audio_underruns'),pcm_underruns=read('pcm_underruns'),
                        full_game_parity=False,hardware_tested=False)
            (OUT/'checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
        finally:
            if 'a' in locals():a.close()
            proc.terminate()
            try:proc.wait(timeout=5)
            except subprocess.TimeoutExpired:proc.kill();proc.wait()
if __name__=='__main__':main()
