"""Real pad input, source run speed/stamina and independent HUD pixel checks."""
import os
from pathlib import Path
import numpy as np
from PIL import Image

OUT=Path(os.environ.get('UMK3_CHECK_ASSETS',Path(__file__).resolve().parents[1]/'build/actors'))


def exercise(api,symbols,reset):
    cases=[]
    from native_fixture import Scene
    from native_picture import Pictures
    scene=Scene(api,symbols)
    pictures=Pictures(OUT)
    def read(name,n=1):return scene.read(name,n)
    def value(name,player=0):return read(name,2)[player]
    def write(name,values):scene.write(name,values)
    def run(name):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[name]//2}');api.wait()
    def fields(n=1):
        for _ in range(n):run('mk_simulated')
    def input_(player,key):api.command(f'SET_INPUT {player} {key} 2000')
    def until(predicate,label):
        for _ in range(16):
            fields()
            if predicate():return
        raise AssertionError(label)
    def pad(player):return int.from_bytes(read('mk_psx_buttons',4)[player*2:player*2+2],'little')
    def clean(fighter,player=0,mirror=False):
        reset(fighter,mirror)
        write('mk_stage',[6]);write('mk_camera',[48])
        x=[0,112] if not mirror else [112,0]
        if player:x.reverse()
        write('mk_x',x);scene.face_players()
        for _ in range(3):run('mk_presented')
    def position(player):
        return scene.q4(player)
    def unpack(data,width,height):
        p=np.frombuffer(data,np.uint8).reshape(height,width//2)
        return np.stack((p>>4,p&15),axis=-1).reshape(height,width)
    def meter(drawn):
        actual=unpack(api.memory('SPIRAM',read('walk_front')[0]*65536+11*80,240),160,3)
        expected=np.full((3,160),15,np.uint8)
        for player,left in enumerate((3,131)):
            expected[0,left:left+26]=1;expected[2,left:left+26]=1
            expected[1,left]=expected[1,left+25]=1
            pixels=list(range(left+1,left+25))
            if player:pixels.reverse()
            expected[1,pixels[:drawn.val('mk_stamina',player)//2]]=2
        assert np.array_equal(actual,expected),'stamina HUD pixels'
    def picture(fighter):
        image=unpack(api.memory('SPIRAM',read('walk_front')[0]*65536,10240),160,128)
        p=np.frombuffer(read('walk_palette',16),np.uint8).astype(int)
        colors=np.stack(((p&7)*255//7,((p>>3)&7)*255//7,(p>>6)*85),axis=-1).astype(np.uint8)
        Image.fromarray(colors[image]).resize((640,512),Image.Resampling.NEAREST).save(OUT/f'run-{fighter}.png')
    # Physical diamond positions, with the user's exact PS1-to-SNES mapping.
    # Native action/strike IDs distinguish all four face-button actions.
    for player in (0,1):
        for raw,ps1,animation in ((2,0x80,14),(512,0x10,17),(256,0x20,18),(1,0x40,15)):
            clean(1,player)
            input_(player,raw)
            until(lambda:pad(player)==ps1,('pad sample',player,raw))
            scene.capture()  # An already captured earlier picture may present first.
            kind={14:0,15:1,17:2,18:3}[animation]
            assert value('mk_strike_kind',player)==kind and value('mk_action',player)==(1 if kind<2 else 2),(player,raw,'native face-button action/strike',value('mk_action',player),value('mk_strike_kind',player))
        for raw,ps1,stance in ((1024,0x0a,0),(2048,0x05,2),(3072,0x0f,2)):
            clean(1,player)
            input_(player,raw)
            until(lambda:pad(player)==ps1,('shoulder sample',player,raw))
            fields(3)
            assert value('mk_stance',player)==stance and value('mk_running',player)==0
        cases.append(dict(player=player,test='Square=Y Triangle=X Circle=A Cross=B; L Run R Block'))
    print('Both pad mappings and shoulder roles passed',flush=True)
    for fighter in (1,2,3,5,6,4,7,8):
        for mirror in (False,True):
            player=int(mirror)  # Exercise both pads and both facing directions.
            clean(fighter,player,mirror)
            forward=64 if mirror else 128
            input_(player,forward|1024)
            until(lambda:value('mk_running',player)==1,(fighter,mirror,'run did not start'))
            before=position(player);stamina=value('mk_stamina',player)
            remainder=int.from_bytes(read('mk_motion_remainder',4)[player*2:player*2+2],'little')
            fields(6)
            delta=position(player)-before
            expected=(remainder+(-1 if mirror else 1)*6*0x66666)//8192
            assert delta==expected,(fighter,mirror,delta,expected,'native run velocity')
            assert value('mk_stamina',player)==stamina-6
            drawn=scene.capture()
            assert pictures.shown(scene,player) in pictures.animation(fighter,39),'native run picture'
            meter(drawn)
            if not mirror:picture(fighter)
            # Source JOY_RUN stays active when Run is released but Forward stays held.
            input_(player,forward)
            until(lambda:not(pad(player)&0x0a),'run release not sampled')
            assert value('mk_running',player)==1
            input_(player,forward|1024)
            for _ in range(64):
                fields()
                if not value('mk_stamina',player) and not value('mk_running',player):break
            assert value('mk_stamina',player)==0 and value('mk_running',player)==0
            fields(20)
            assert value('mk_stamina',player)==0,'held Run refilled an exhausted bar'
            assert value('mk_stance',player)==0,'empty Run became Block'
            meter(scene.capture())
            input_(player,0)
            until(lambda:pad(player)==0,'release not sampled')
            delay=value('mk_run_delay',player)
            assert 0<delay<=40
            fields(delay)
            assert value('mk_stamina',player)==0
            fields(5)
            assert value('mk_stamina',player)==5,'stamina did not refill once per field'
            fields(50)
            assert value('mk_stamina',player)==48
            meter(scene.capture())
            cases.append(dict(fighter=fighter,player=player,facing=int(mirror),test='speed, native animation, drain, exhaustion, delay, refill, HUD'))
        print(f'Run/stamina passed for fighter {fighter}',flush=True)
    # No backward running. R interrupts a run and wins if both shoulders are held.
    clean(1)
    input_(0,64|1024)
    fields(12)
    assert value('mk_running')==0 and value('mk_stamina')==48
    input_(0,128|1024)
    until(lambda:value('mk_running')==1,'run did not start for cancel test')
    input_(0,128|2048|1024)
    until(lambda:value('mk_stance')==2,'R did not interrupt running')
    assert value('mk_running')==0
    before=position(0);fields(6)
    assert position(0)==before,'Block moved forward'
    clean(1)
    input_(0,128|1024)
    until(lambda:value('mk_running')==1,'run did not start for attack test')
    input_(0,128|1024|2)
    until(lambda:value('mk_action')==1,'run did not cancel into punch')
    assert value('mk_running')==0
    # Enter a real round reset through RoundStep/RoundAdvance, not by replacing bars.
    input_(0,0);input_(1,0)
    # This fixture jumps directly past the victory delay. Stop the actual
    # streams as well as its diagnostic: a still-playing Run voice otherwise
    # correctly keeps MK_SFX_IDLE false after AudioService recomputes it.
    write('spiram_adpcm_sfx_active',[0,0]);write('spiram_adpcm_sfx_volume',[0,0])
    write('sfx_left',[0]*4);write('queued_name',[255])
    write('mk_stamina',[3,7]);write('mk_run_delay',[30,30]);write('mk_running',[1,1])
    write('mk_round_state',[2]);write('mk_round_tick',[120,0]);write('mk_sfx',[255])
    write('mk_ending_done',[1,1]);write('mk_round_wins',[0,0]);write('mk_round_winner',[0]);write('mk_flawless',[0])
    fields()
    assert read('mk_stamina',2)==bytes([48,48]) and read('mk_running',2)==bytes(2)
    assert read('mk_run_delay',2)==bytes(2)
    cases.append(dict(test='backward input, Block priority, punch cancellation, round reset'))
    return dict(passed=True,cases=cases,native_run_velocity=0x66666,full_stamina=48,recovery_delay=40)
