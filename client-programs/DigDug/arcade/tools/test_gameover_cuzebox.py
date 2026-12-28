#!/usr/bin/env python3
"""Verify linked Game Over text onset, sound-release ordering and native glyphs."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import sys
from cuzebox_session import launch
from native_scene_oracle import current_descriptors

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tools'))
from validate_graphics_contract import array_values
from validate_mode13_blitter import EXT_TO_STD
from blitter_runner import fast_to_standard
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--elf',type=Path,default=ROOT/'arcade/game-128k/DIGDUG-arcade-128k.elf')
p.add_argument('--emulator',type=Path,default=ROOT/'../../../cuzebox-ex/cuzebox')
a=p.parse_args();build=a.elf.resolve().parent
oracle_path=ROOT/'arcade/generated/gameover-rom.json';oracle=json.loads(oracle_path.read_text());assert oracle['passed']
base=int(re.search(r'#define ARCADE_TEXT_BASE (\d+)u',(ROOT/'arcade/generated/game_assets.inc').read_text())[1])
expected=[[72+n*8,168,base+glyph,64] for n,glyph in enumerate((3,0,4,2,255,5,7,2,6)) if glyph!=255]
sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
assert oracle['sprite_rom_sha256']==hashlib.sha256(b''.join((ROOT/f'assets/arcade/dd1.{n}').read_bytes() for n in (15,14,13,12))).hexdigest()
assert oracle['character_rom_sha256']==sha(ROOT/'assets/arcade/dd1.9')
result=dict(elf_sha256=sha(a.elf),uze_sha256=sha(a.elf.with_suffix('.uze')),emulator_sha256=sha(a.emulator),native_oracle_sha256=sha(oracle_path))
captures=[];checks=[]
with launch(a.emulator,a.elf.with_suffix('.uze'),a.elf) as s:
    s.mark_stack();s.boot_to_title();at_entry=False
    def enter():
        global at_entry
        if not at_entry:s.run_to('ArcadeFrame');at_entry=True
    def frame():
        global at_entry
        enter();s.step_out();at_entry=False
        assert s.memory('arcade_overruns')==[0] and s.memory('namco_underruns')==[0]
    def clock(value=0):
        enter();s.write_sram(s.symbols['arcade_game_state']-0x800000+13,list(value.to_bytes(4,'little')))
    def prepare():
        global at_entry
        s.command('SET_INPUT 0 0 1200');s.write('arcade_requested_round',[1]);s.frames(16)
        at_entry=False;enter();assert s.memory('arcade_load_state')==[0]
        g=[0]*54
        for n,value in {1:80,2:2,3:2,5:128,6:50,7:1}.items():g[n]=value
        enemies=[0]*88
        for slot in range(8):enemies[slot*11+2]=128;enemies[slot*11+8]=50
        s.write('arcade_game_state',g);s.write('arcade_enemies',enemies)
        s.write('arcade_rocks',[96,255,0]*6);s.write('arcade_inflate',[0]*8)
        s.write('arcade_fruit',[0]*5);s.write('arcade_progress',[128,0,104,16])
        s.write('arcade_life',[1,0,0,0]);s.write('arcade_intro',[0]);s.write('arcade_sound_ram',[0]*155)
        s.write('arcade_sound_mode',[0]);s.write('arcade_old_pad',[0,0]);s.write('joypad1_status_lo',[0,0])
    def words(want,label):
        values=current_descriptors(s);actual=[values[n:n+4] for n in range(0,len(values),4)]
        assert actual==(expected if want else []),(label,actual)
        checks.append(label)
    def capture(label):
        before=s.memory('arcade_life',4);s.run_to('ProcessSprites');s.step_out()
        assert s.memory('arcade_life',4)==before,'Capture crossed another logic field'
        path=build/f'world-cuex-gameover-{label}.json';s.snapshot(path);captures.append(path.name)
        assert s.memory('free_tile_index')[0]<=56
    prepare();frame();assert s.memory('arcade_life',4)[:2]==[6,65]
    words(False,'entry tick has no words');capture('entry')
    frame();assert s.memory('arcade_life',4)[:2]==[6,64]
    words(True,'words on following tick');capture('words')
    # Verify the actual linked text pixels against native 16x16 word sprites.
    palette=array_values(ROOT/'data/graphics/graphics.inc','game_palette')
    master=(ROOT/'assets/arcade/136007.113').read_bytes();clut=(ROOT/'assets/arcade/136007.111').read_bytes()
    def prom(v):return (33*(v&1)+71*((v>>1)&1)+151*((v>>2)&1),33*((v>>3)&1)+71*((v>>4)&1)+151*((v>>5)&1),71*((v>>6)&1)+151*((v>>7)&1))
    def rgb(v):return ((v&7)*255//7,((v>>3)&7)*255//7,((v>>6)&3)*255//3)
    target=prom(master[16+(clut[12*4+3]&15)])
    colour=min(range(15),key=lambda n:sum((x-y)**2 for x,y in zip(rgb(palette[n]),target)))
    pixels=set()
    for x,y,index,flags in expected:
        tile=fast_to_standard(bytes(s.read('FLASH',s.symbols['bonus_sprite_tiles']+index*32,32)),EXT_TO_STD)
        for py in range(8):
            for px in range(8):
                pen=(tile[py*4+px//2]>>(4*(px&1)))&15
                if pen!=15:
                    assert pen==colour
                    pixels.add((x-72+px,y-168+py))
    assert pixels==set(map(tuple,oracle['word_pixels']))
    result['linked_native_word_pixels']=len(pixels)
    # CPU0 $08B0 samples the shared sound request directly on each tick.
    enter();clock();s.write('arcade_life',[6,56,0,0]);s.write('arcade_sound_ram',[0,0,0,1]);frame()
    assert s.memory('arcade_life')[0]==6 and s.memory('arcade_life',4)[1]==56
    words(True,'sound busy hold');capture('hold')
    enter();g=s.memory('arcade_game_state',54);g[19]=1;s.write('arcade_game_state',g);frame()
    s.frames(30);assert s.memory('arcade_life',4)[1]==56
    words(True,'pause holds the native timer');capture('paused')
    enter();g=s.memory('arcade_game_state',54);g[19]=0;s.write('arcade_game_state',g)
    clock();s.write('arcade_sound_ram',[0]*155);frame()
    assert s.memory('arcade_life',4)[1]==55
    words(True,'first sound-clear tick advances');capture('release-wait')
    clock();frame();assert s.memory('arcade_life',4)[1]==54
    words(True,'subsequent sound-clear tick advances');capture('release')
    enter();clock(23624997-1);s.write('arcade_life',[6,56,0,0]);s.write('arcade_sound_mode',[128]);frame()
    assert s.memory('arcade_life',4)[1]==54;words(True,'double-tick release advances on both ticks')
    clock();s.write('arcade_life',[6,1,0,0]);frame();assert s.memory('arcade_life',4)[:2]==[6,0]
    words(True,'timer zero retains words');capture('zero')
    frame();assert s.memory('arcade_life')[0]==7;words(True,'console finish retains words until scene change')
    prepare();clock(23624997-1);frame();assert s.memory('arcade_life',4)[:2]==[6,64]
    words(True,'double-tick entry shows words after second tick');capture('double-entry')
    prepare();frame();words(False,'restart from entry delay');enter()
    s.write('joypad1_status_lo',[8,0]);s.write('arcade_old_pad',[0,0]);frame();s.frames(16)
    assert s.memory('arcade_game_state',54)[7]==1 and s.memory('arcade_life',4)[2]==2
    assert not s.memory('arcade_sound_mode')[0]&128
    result.update(s.stack_usage(),checks=checks,pixel_captures=captures,producer_overruns=0,sound_underruns=0,passed=True)
(build/'cuex-gameover.json').write_text(json.dumps(result,indent=2)+'\n')
print(f'AVR Game Over: PASS ({len(checks)} timing/pause/restart checks, 241 native word pixels, {len(captures)} compositor captures)')
