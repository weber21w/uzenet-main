"""Native Tail Key chest, keyhole, open gate and ordinary dungeon travel."""
import re
from emulator_test import ROOT
from test_scanout import symbols

def check(api,out,load,press,run_to):
    s=symbols('combat');src=ROOT/'default/combat'
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
    def flags(v):api.command(f'WRITE_MEM SPIRAM 102482 {v}')
    def frames(n):
        api.frames(n)
        assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
    def close():
        for _ in range(30):
            if not read('dialogue'):return
            press(256,2,5)
        raise AssertionError('Dialogue did not close')
    chest=int(re.search(r'#define OPENING_CHEST (\d+)',(src/'opening.h').read_text())[1])
    def patch_matches(room,cell):
        raw=(src/f'R{room:02X}.DAT').read_bytes()
        for i in range(4):
            target=cell+(i>>1)*20+(i&1);patch=raw[chest+i*33:chest+(i+1)*33]
            assert api.memory('SPIRAM',target*32,32)==patch[1:]
            assert api.memory('SRAM',s['attributes']+target,1)==patch[:1]
    flags(0);load(0x41);press(10);write('actors',[64,64,1,6,0,0]);write('attack',[0])
    money=read('wallets',2);shells=read('seashells');press(256)
    assert read('dialogue')==30 and api.memory('SPIRAM',0x19052,3)==bytes([64,0,0])
    assert read('wallets',2)==money and read('seashells')==shells
    patch_matches(0x41,128);close();press(256)
    assert not read('dialogue') and read('wallets',2)==money and read('seashells')==shells
    load(0x41);patch_matches(0x41,128)
    result={'tail_key_original_chest_personal_file_once_no_currency_or_shell_reward':True,'opened_chest_restored_after_scroll':True}
    # A key in inventory does not by itself open the closed gate.
    load(0xd3);press(10);write('actors',[96,16,1,6,0,0]);press(16,2,4)
    assert not read('interior') and api.memory('SRAM',s['physics']+16,1)==b'\x01'
    flags(0);write('actors',[96,96,1,6,0,0]);press(16)
    assert read('dialogue')==31 and not read('interior');close()
    flags(64);write('actors',[96,96,1,6,0,0]);press(16,2,8)
    assert api.memory('SPIRAM',0x19052,3)==bytes([192,0,0]) and not read('dialogue')
    patch_matches(0xd3,52)
    assert api.memory('SRAM',s['physics']+16,1)==b'\x03'
    assert api.memory('SPIRAM',11880+16,1)==b'\x03'
    result['keyhole_rejects_missing_key_and_unlocks_gate_with_key']=True
    # Ordinary control input must enter without the exploration selector.
    write('actors',[96,32,1,6,0,0]);press(16,24,20)
    assert read('interior')==240 and read('world_room')==22 and not read('exploration')
    result['normal_tail_cave_entry_after_unlock']=True
    write('actors',[72,112,0,6,0,0]);press(32,2,30)
    assert not read('interior') and read('world_room')==0xd3
    patch_matches(0xd3,52)
    load(0xd3);patch_matches(0xd3,52)
    assert api.memory('SRAM',s['physics']+16,1)==b'\x03'
    result['return_warp_and_scrolling_preserve_open_gate']=True
    # Exercise the deferred peer patch paths while standing in each room.
    # Actual UART transport/late-join replay is checked by check_link.py.
    flags(0);load(0xd3);write('link_slot',[0]);write('link_events',[0,96]);frames(8)
    assert api.memory('SPIRAM',0x19052,3)==bytes([192,0,0]);patch_matches(0xd3,52)
    assert api.memory('SRAM',s['physics']+16,1)==b'\x03'
    write('link_events',[0,0]);flags(0);load(0x41);write('link_events',[0,32]);frames(8)
    assert api.memory('SPIRAM',0x19052,3)==bytes([64,0,0]);patch_matches(0x41,128)
    assert read('wallets',2)==money and read('seashells')==shells
    write('link_events',[0,0]);result['remote_chest_and_gate_deferred_pixels_collision_no_duplicate_rewards']=True
    return result
