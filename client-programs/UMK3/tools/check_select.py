"""Physical-pad frontend navigation and exact native selection pixels on AVR."""
import json
from pathlib import Path
from psx_select import compose,save_preview
OUT=Path(__file__).resolve().parents[1]/'build/actors'
ROSTER=(1,2,3,5,6)


def exercise(api,symbols):
    assets=(OUT/'FRONT.DAT').read_bytes();base=assets[:10496];panels=assets[20752:]
    cases=[]
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(n,count=1):return scene.read(n,count)
    def val(n):return int.from_bytes(read(n),'little')
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def press(key,player=0,frames=8):
        api.command(f'SET_INPUT {player} {key} 120');api.frames(frames)
        api.command(f'CLEAR_INPUT {player}');api.frames(4)
    def healthy():
        assert val('walk_error')==val('walk_missed')==val('mk_audio_underflows')==0,'frontend audio/video deadline'
        assert read('audio_sfx_underruns',2)==bytes(2) and val('audio_music_underruns')==0
    def screen(label):
        fighters=tuple(read('mk_fighter',2));mode=val('mk_game_mode')
        expected=compose(base,panels,fighters,mode,active=int(val('mk_front_state')==3))
        actual=api.memory('SPIRAM',61*65536,10240)
        assert actual==expected,(label,'selection pixel mismatch',next((i for i,(a,b) in enumerate(zip(actual,expected)) if a!=b),None))
        assert read('walk_palette',16)==base[:16] and val('mk_music')==9
        healthy();cases.append(dict(test=label,fighters=list(fighters),mode=mode,selection=val('mk_front_state'),pixels_compared=20480))
        return actual
    def choose(fighter,player=0):
        index=1 if val('mk_front_state')==3 else 0
        while read('mk_fighter',2)[index]!=fighter:press(128,player)
        assert read('mk_fighter',2)[index]==fighter
    def pause(destination):
        api.command('SET_INPUT 0 8 120');run('mk_pause_ready')
        api.command('CLEAR_INPUT 0');api.frames(3)
        for _ in range(destination):press(32)
        assert val('mk_pause_choice')==destination
        api.command('SET_INPUT 0 256 120')
        run('mk_title_ready' if destination==2 else 'mk_front_ready')
        api.command('CLEAR_INPUT 0');api.frames(4)
    guard=symbols['__bss_end']&4095
    api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    api.frames(4);assert read('mk_fighter',2)==bytes([1,2]) and val('mk_front_state')==2
    save_preview(screen('initial native grid, both previews and cursors'),OUT/'selection-emulator-native.png')
    api.screenshot(OUT/'selection-emulator.png')
    # Two rows of four: up and down change rows, sideways wraps through both.
    for key,fighter in ((128,2),(32,4),(64,6),(16,1),(64,8),(16,5),(128,6),(32,1)):
        count=int.from_bytes(read('audio_effects',2),'little')
        press(key);assert read('mk_fighter',2)[0]==fighter
        assert int.from_bytes(read('audio_effects',2),'little')==count+1 and val('audio_sfx_last')==3
        screen('P1 portrait, name and stance track directional navigation')
    press(32,frames=24);assert read('mk_fighter',2)[0]==6
    screen('held direction moves once');press(16)
    press(8);assert val('mk_front_state')==3
    screen('P1 confirmation activates P2')
    for key,fighter in ((32,4),(64,6),(16,1),(128,2)):
        press(key,1);assert read('mk_fighter',2)[1]==fighter
        screen('P2 portrait, name and facing track pad 2 navigation')
    press(64,1);assert read('mk_fighter',2)==bytes([1,1])
    save_preview(screen('overlapping P1/P2 cursors stay visible'),OUT/'selection-overlap.png')
    press(1,1);assert val('mk_front_state')==2;screen('P2 Back returns to P1')
    press(4,frames=24);assert val('mk_game_mode')==0;screen('Select toggles CPU once and hides inactive P2 preview')
    press(4);press(8);assert val('mk_front_state')==3
    press(128,0);assert read('mk_fighter',2)[1]==2;screen('P1 pad also controls P2 selection')
    press(4,1);assert val('mk_game_mode')==0 and val('mk_front_state')==2
    screen('switching to CPU cancels P2 selection')
    press(4);press(8);assert val('mk_front_state')==3
    press(4,0,frames=24);assert val('mk_game_mode')==0 and val('mk_front_state')==2,'held P1 Select toggled twice after leaving P2'
    screen('held P1 Select cancels P2 exactly once')
    healthy();api.command('SET_INPUT 0 8 120');run('mk_fight_ready')
    api.command('CLEAR_INPUT 0');api.frames(8)
    assert val('mk_game_mode')==0 and read('mk_roster',2)[0]==1 and read('mk_roster',2)[1] in (2,3,4,5,6,7)
    healthy();cases.append(dict(test='CPU selection enters a real fight with a supported opponent'))
    pause(1);assert val('mk_front_state')==2;screen('pause returns to native select and restores its palette')
    press(4);assert val('mk_game_mode')==1
    choose(3);press(8);assert val('mk_front_state')==3
    choose(6,1);screen('native grid chooses Sonya versus Sektor')
    api.command('SET_INPUT 1 8 120');run('mk_fight_ready')
    api.command('CLEAR_INPUT 1');api.frames(8)
    assert read('mk_roster',2)==bytes([3,6]) and read('walk_palette',16)!=base[:16]
    healthy();cases.append(dict(test='versus selection loads the chosen native fighters and gameplay palette'))
    pause(2);assert val('mk_front_state')==1 and val('mk_music')==10
    assert read('walk_palette',16)==assets[10496:10512]
    assert api.memory('SPIRAM',61*65536,10240)==assets[10512:20752]
    healthy();api.command('SET_INPUT 1 8 120');run('mk_front_ready')
    api.command('CLEAR_INPUT 1');api.frames(4);screen('title Start returns to native selection')
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'frontend stack overwrote SRAM guard'
    print('Native selection, both pads/modes, preview/cursor pixels and title/pause flows passed',flush=True)
    return dict(passed=True,cases=cases,stack_guard_bytes=16,pixels_compared=sum(c.get('pixels_compared',0) for c in cases))
