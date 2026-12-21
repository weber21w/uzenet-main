"""Original Tail Cave spike traps, Nightmare Key chest and boss door."""
from pathlib import Path
from pack_sprites import unpack
from room_pack import read_pack

ROOT = Path(__file__).resolve().parents[1]


def check(api, enter, run_to, frames, press, read, write, check_patch, dismiss, symbols):
    def items():
        return api.memory('SPIRAM', 0x10f53, 3)

    room = enter(0x0b)
    assert read('entity_count') == bytes([4])
    assert items() == bytes([7, 0, 0])
    for cell in (4, 5):
        assert api.memory('SRAM', symbols['physics'] + cell, 1) == bytes([0x98])
    write('actors', [72, 8, 1, 6, 0, 0])
    press(16)
    assert read('dialogue') == bytes([254])
    dismiss()
    assert read('world_room') == bytes([room]) and items() == bytes([7, 0, 0])

    # A single original trap isolates each state, including the original home
    # coordinates still held in the room's immutable entity records.
    enter(0x0b)
    write('entity_count', [1])
    write('actors', [80, 56, 2, 6, 0, 0, 16, 16, 0, 2, 39, 0])
    press(0, 8, 0)
    assert read('actors', 12)[6:12] == bytes([16,16,0,2,39,0])
    write('actors', [64, 16, 2, 6, 0, 0])
    press(1, 30, 0)
    actor = read('actors', 12)
    assert actor[3] == 5 and actor[9] == 2, list(actor)
    assert actor[8] & 12 == 8, list(actor)
    press(128,8,0)
    assert read('actors',4) == bytes([72,16,3,5]), list(read('actors',12))
    write('actors', [80,56,1,6,0,0])
    press(0, 180, 0)
    assert read('actors', 12)[6:11] == bytes([16,16,0,2,39])
    # Sword and remote hits cannot kill or displace a trap.
    write('actors', [32,16,2,6,0,0])
    write('attack', [14])
    write('assist_pending', [1]);write('assist_x',[16]);write('assist_y',[16])
    frames(2)
    assert read('actors', 12)[9:11] == bytes([2,39])
    # Jumping over the same charge prevents contact damage.
    enter(0x0b)
    write('entity_count', [1])
    write('actors', [48,16,2,6,0,0,16,16,0,2,39,0])
    write('invincible', [0])
    press(257, 24, 0)
    assert read('actors', 4)[3] == 6, list(read('actors',12))

    for index,direction in ((0,3),(1,2),(2,1),(0,0)):
        enter(0x0b)
        homes=((16,16),(128,16),(16,96),(128,96))
        x,y=homes[index]
        dx=(direction==3)-(direction==2);dy=(direction==0)-(direction==1)
        actors=[x+32*dx,y+32*dy,0,6,0,0]
        for i,(hx,hy) in enumerate(homes):
            actors.extend((hx,hy,0,2 if i==index else 0,39,0))
        write('actors',actors);write('invincible',[255])
        press(0,4,0)
        trap=read('actors',30)[6+index*6:12+index*6]
        assert trap[2] == direction|4, (direction,list(trap))
        assert (trap[0]-x)*dx+(trap[1]-y)*dy > 0, (direction,list(trap))
        write('actors',[80,56,0,6,0,0]);press(0,200,0)
        trap=read('actors',30)[6+index*6:12+index*6]
        assert trap[:3] == bytes([x,y,0]), (direction,list(trap))

    # Exact mirrored source sprite, both players and a sword at all offsets.
    enter(0x0b)
    press(10)
    obj = unpack(read_pack((ROOT/'default/rooms/packs/1_0B_00_0.RPK').read_bytes())['parts']['sprites_4bpp'][0x50*32:0x52*32])
    expected = bytes((0,5,12,7)[obj[y*8+min(x,15-x)]] for y in range(16) for x in range(16))
    times = []
    for offset in range(64):
        ox, oy = offset&7, offset>>3
        write('actors', [96+ox,64+oy,1,6,0,0,
                         16+ox,16,0,2,39,0,128,16+oy,0,2,39,0,
                         16,96-oy,0,2,39,0,128-ox,96,0,2,39,0])
        write('link_peer', [room,240,64+ox,64+oy,70])
        write('link_ready', [1]);write('link_peer_age',[0]);write('attack',[12])
        begin=run_to('opening_prepare_begin');end=run_to('opening_prepare_end')
        times.append(end-begin)
        assert read('live_error') == read('live_missed') == b'\0', (offset,list(read('live_error')),list(read('live_missed')),list(read('live_peak')),end-begin)
        assert read('music_underruns',2) == bytes(2)
        # Trap 0 has no overlapping actor. Compare framebuffer inks to source.
        for y in range(16):
            row = api.memory('SPIRAM', 0x12000+(16+y)*80+(16+ox)//2,9)
            inks = [ink for b in row for ink in (b>>4,b&15)][ox%2:ox%2+16]
            for x,c in enumerate(expected[y*16:(y+1)*16]):
                if c:
                    assert inks[x] == c, (offset,x,y,inks[x],c)
    assert max(times) < 212800, max(times)
    write('link_ready',[0])
    print(f'Spike trap directions, return, contact and source pixels passed at {max(times)} cycles',flush=True)

    # The upper passage starts in the already visited Small Key chest room.
    # Room 0F's blocks separate it from the lower locked-door approach.
    enter(0x0e)
    write('actors',[144,32,3,6,0,0]);press(128,16,100)
    assert read('world_room') == bytes([14])
    press(128,16)
    press(16,16)
    write('invincible',[255])
    for _ in range(20):
        x=read('actors',1)[0]
        if x>=112:break
        press(128,min(8,112-x))
        press(256,wait=16)
    assert read('actors',1) == bytes([112]), list(read('actors',18))
    press(16,32,100)
    assert read('world_room') == bytes([8])
    press(16,28)
    press(64,16)
    write('invincible',[255])
    press(257|64,32)
    assert read('actors',2)[0] <= 64, list(read('actors',6))
    press(64,32)
    press(32,16)
    press(64,16)
    press(16,1)
    press(256,wait=22)
    assert api.memory('SRAM',symbols['physics']+52,1) == b'\0'
    check_patch(8,52,0)
    press(16,80)
    assert read('actors',2)[1] <= 24, list(read('actors',6))
    press(64,48,100)
    assert read('world_room') == bytes([7]), list(read('actors',6))
    press(64,80)
    press(32,24-read('actors',2)[1])
    # Face the chest from the walkable upper half of the railing.
    press(64,13)
    assert read('actors',2) == bytes([64,24]), list(read('actors',6))
    press(16,1)
    press(256)
    assert items() == bytes([15,0,0]) and read('dialogue') == bytes([254]), (list(items()),list(read('actors',6)),list(read('dialogue')))
    dismiss()
    press(128,24)
    check_patch(7,14,0)
    press(256)
    assert read('dialogue') == b'\0' and items() == bytes([15,0,0])
    enter(0x08)
    check_patch(7,14,0)

    room = enter(0x0b)
    write('actors',[72,8,1,6,0,0])
    write('invincible',[255])
    press(16,4)
    assert items() == bytes([31,0,0])
    for i,cell in enumerate((4,5)):
        assert api.memory('SRAM',symbols['physics']+cell,1) == b'\0'
        check_patch(room,cell,i)
    enter(0x0b)
    for i,cell in enumerate((4,5)):
        check_patch(room,cell,i)

    # Separate file still has the closed chest and locked boss door.
    press(10);write('selection',[1])
    enter(0x0b)
    for cell in (4,5):
        assert api.memory('SRAM',symbols['physics']+cell,1) == bytes([0x98])
    enter(0x08)
    assert items() == bytes([31,0,0])
    write('actors',[64,24,1,6,0,0]);press(256)
    assert items() == bytes([31,8,0])
    dismiss()
    press(10);write('selection',[0])
    api.command('WRITE_MEM SPIRAM 69459 31 0 0')
    enter(0x0b)
    print(f'Spike traps, Nightmare Key chest and boss door passed at {max(times)} cycles',flush=True)
    return {'trap_states_shield_damage_jump_immunity_and_source_pixels':True,
            'nightmare_chest_boss_door_and_file_isolation':True,
            'worst_cycles':max(times)}
