"""AVR sword phases, transient lifetime and the new C2/C3 overworld edge."""
import json
from PIL import Image
from test_scanout import symbols
from export_ladx import rgb_dac

def check(api,out):
    s=symbols('combat')
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v,offset=0):api.command(f'WRITE_MEM SRAM {s[n]+offset} '+' '.join(map(str,v)))
    def press(mask,n=1,wait=3):api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+wait)
    write('opening_room',[1]);write('opening_phase',[3]);write('interior',[0])
    write('dialogue',[0]);write('entity_count',[0]);write('attack',[0]);write('physics',[0]*80)
    write('world_room',[0xc2]);write('actors',[144,64,3,6,0,0]);press(128,2,160)
    assert read('world_room')==0xc3 and read('entity_count')==3
    assert all(api.memory('SRAM',s['actors']+i*6+4,1)==b'\x09' for i in (1,2,3))
    write('entity_count',[0]);write('physics',[0]*80);write('swords',[1<<read('selection')])
    pictures=[]
    for direction in range(4):
        for timer in (15,12,9):
            write('actors',[64,56,direction,6,0,0]);write('attack',[timer]);write('invincible',[0])
            api.command('SET_INPUT 0 128 1');api.frames(1)
            assert list(api.memory('SRAM',s['actors'],3))==[64,56,direction], 'Swing must lock movement and facing'
            assert read('attack')==timer-1
            # Preserve a rendered frame for each original pose, using SPI pixels.
            attrs=api.memory('SRAM',s['attributes'],360);pal=api.memory('SRAM',s['live_palette'],128)
            fb=api.memory('SPIRAM',0x12000,11520)
            im=Image.new('RGB',(160,144));im.putdata([rgb_dac(pal[attrs[y//8*20+x//8]*16+((fb[y*80+x//2]>>(0 if x&1 else 4))&15)]) for y in range(144) for x in range(160)])
            pictures.append(im)
    sheet=Image.new('RGB',(480,576))
    for i,im in enumerate(pictures):sheet.paste(im,(i%3*160,i//3*144))
    sheet.save(out/'sword-phases.png')
    # Kill an Octorok and observe a live poof after its collision body is gone.
    write('attack',[0]);write('actors',[64,56,3,6,0,0,80,56,0,1,9,0]);write('entity_count',[1])
    press(0);press(256)
    assert api.memory('SRAM',s['actors']+9,2)==bytes([0,254]),'Missing defeat effect'
    assert 0<api.memory('SRAM',s['actors']+11,1)[0]<=16
    api.screenshot(out/'defeat-effect.bmp')
    api.frames(20);assert api.memory('SRAM',s['actors']+10,1)[0] in (0,252,253),'Effect failed to expire into a valid drop'
    # Seed one cuttable cell so the runtime must patch it and retain debris.
    write('entity_count',[0]);write('actors',[64,56,3,6,0,0]);write('attack',[0])
    object_index=45
    address=18565+object_index//8
    api.command(f'WRITE_MEM SPIRAM {address} {1<<(object_index%8)}')
    press(0);press(256)
    assert read('cut_time')>0 and read('cut_effect')==object_index,'Missing cut debris'
    api.screenshot(out/'cut-effect.bmp')
    api.frames(20);assert read('cut_time')==0
    write('actors',[0,64,2,6,0,0]);write('physics',[0]*80);press(64,2,160)
    assert read('world_room')==0xc2,'New edge is not reversible'
    assert not read('live_error') and not read('live_missed')
    result=dict(passed=True,sword_poses=12,movement_locked=True,defeat_effect=True,cut_effect=True,new_room='C3',return_edge=True)
    (out/'action-results.json').write_text(json.dumps(result,indent=2));return result
