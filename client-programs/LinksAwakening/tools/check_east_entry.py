"""Focused forest fixture; full forest regression separately walks from Mabe."""
from test_scanout import symbols
from check_scroll import check as check_scroll

def check(api,out):
    s=symbols('combat')
    def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
    def settle():
        for _ in range(80):
            assert api.memory('SRAM',s['live_error'],1)==b'\0'
            if api.memory('SRAM',s['live_enabled'],1)==b'\1':api.frames(3);return
            api.frames(10)
        raise AssertionError('Focused fixture load timeout')
    def press(mask):api.command(f'SET_INPUT 0 {mask} 2');api.frames(122);settle()
    settle()
    if api.memory('SRAM',s['screen'],1)==b'\0':
        write('created',[1]);write('opening_done',[1]);write('shields',[1]);press(8)
    else:press(4)
    press(256)
    assert api.memory('SRAM',s['screen'],1)==b'\4','Focused fixture did not enter bedroom'
    write('actors',[72,95]);press(32)
    assert api.memory('SRAM',s['world_room'],1)==b'\xa2','Focused fixture did not exit bedroom'
    bit=1<<api.memory('SRAM',s['selection'],1)[0]
    write('swords',[bit]);write('forest_seen',[bit])
    # Seed the northern edge fixture and let the real SD loader enter 80.
    # Subsequent checks cover authored edges, all scroll pixels and gameplay.
    write('world_room',[0x90]);write('actors',[96,0,1,6,0,0]);press(16)
    assert api.memory('SRAM',s['world_room'],1)==b'\x80',{n:list(api.memory('SRAM',s[n],1)) for n in ('world_room','screen','opening_room','opening_phase','dialogue','scroll_state')}
    result=check_scroll(api,out)
    from check_actions import check as check_actions
    result['actions']=check_actions(api,out)
    press(4);press(12)
    return result
