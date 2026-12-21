"""Read library books through the real entrance, dialogue and return paths."""
import json
from test_scanout import symbols

def check(api,out):
    s=symbols('combat')
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
    def press(mask,n=1,wait=4):api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+wait)
    write('entity_count',[0]);write('attack',[0]);write('dialogue',[0]);write('physics',[0]*80)
    write('world_room',[0xb0]);write('actors',[48,33,1,6,0,0]);press(16,2,180)
    assert read('interior')==4 and read('live_enabled') and not read('live_error')
    raw=(out/'I04.DAT').read_bytes();fb=api.memory('SPIRAM',0x12000,10240)
    for i in range(8):
        bx=(16,48,96,128)[i&3]+4;by=32 if i<4 else 80
        for y in range(by,by+16):
            for x in range(bx,bx+8):
                source=raw[(y//8*20+x//8)*32+y%8*4+x%8//2]
                actual=fb[y*80+x//2]
                shift=0 if x&1 else 4
                assert (source>>shift)&15==(actual>>shift)&15,'Library art was not displayed'
    api.screenshot(out/'library-books.bmp')
    initial=read('wallets',2);read_books=[]
    for i in (0,1,2,3,4,5,7):
        write('attack',[0]);write('actors',[(16,48,96,128)[i&3],46 if i<4 else 94,1,6,0,0])
        press(0);press(256)
        expected=15+(6 if i==7 else i)
        assert read('dialogue')==expected,(i,read('dialogue'))
        if not read_books:api.screenshot(out/'library-reading.bmp')
        for _ in range(80):
            if not read('dialogue'):break
            assert read('live_enabled') and not read('live_missed')
            press(256)
        assert not read('dialogue'),'Book dialogue did not close'
        read_books.append(i)
    assert read('wallets',2)==initial,'Reading awarded an unrelated pickup'
    write('actors',[72,111,0,6,0,0]);press(32,2,180)
    assert not read('interior') and read('world_room')==0xb0
    assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
    result=dict(passed=True,books_displayed=8,books_read=7,no_dialogue_blanks=True,return_exit=True,
                limitation='Atlas map display is not implemented.')
    (out/'library-results.json').write_text(json.dumps(result,indent=2));return result
