"""Walk west after Tail Cave; verify the original owl message and departure."""
import json,re,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]


def check(api,s,negative_cases=False):
    def read(name,n=1):return api.memory('SRAM',s[name],n)
    def write(name,values):api.command(f'WRITE_MEM SRAM {s[name]} '+' '.join(map(str,values)))
    def run(name):
        api.command(f'RUN_TO {s[name]//2}')
        for _ in range(1000):
            state=api.command('RUN_STATUS')
            if state['paused'] and not state['run_target_active']:return api.command('READ_REGS')['cycle']
            time.sleep(.005)
        raise TimeoutError(name)
    def healthy():
        assert read('live_error')==read('live_missed')==read('chain_error')==b'\0',{n:list(read(n)) for n in ('live_error','live_missed','chain_error')}
        assert read('music_underruns',2)==bytes(2)
    def press(mask,n=2):
        api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+2)
        run('opening_prepare_end');healthy()
    def until(test):
        for _ in range(200):
            if test():return
            press(0,4)
        raise AssertionError({n:list(read(n)) for n in ('world_room','actors','dialogue','opening_phase','scroll_state')})
    def cross(mask,room):
        for _ in range(60):
            if read('world_room')==bytes([room]) and read('scroll_state')==b'\0':return
            press(mask,4)
        raise AssertionError(('Room edge blocked',room,list(read('actors',6))))
    assert read('world_room')==b'\xd3' and read('interior')==b'\0'
    run('opening_prepare_end')
    guards=[];address=s['__bss_end'];end=api.command('READ_REGS')['sp']-48
    while address<end:
        count=min(end-address,4096-(address&4095),128)
        guards.append((address&4095,count));address+=count
    for address,count in guards:api.command(f'WRITE_MEM SRAM {address} '+' '.join(['165']*count))
    if negative_cases:api.command('WRITE_MEM SPIRAM 69459 127 0 0')
    # Actual input from the instrument's authored return coordinate.
    press(32,16);press(128,16);press(32,64)
    press(64,130)
    until(lambda:read('world_room')==b'\xd2' and read('scroll_state')==b'\0')
    if negative_cases:
        press(0,16);assert read('dialogue')==b'\0','Owl appeared before the Cello'
        write('swords',[0]);api.command('WRITE_MEM SPIRAM 69459 255 0 0')
        press(0,16);assert read('dialogue')==b'\0','Swordless owl event'
        write('swords',[3]);write('selection',[1]);press(0,16)
        assert read('dialogue')==b'\0','Another file inherited the instrument'
        write('owl_seen',[17]);api.command('WRITE_MEM SPIRAM 69460 255')
        press(0,16);assert read('dialogue')==b'\0','Completed event repeated for file two'
        write('selection',[0]);write('swords',[1]);write('exploration',[1])
        press(0,16);assert read('dialogue')==b'\0','Event interrupted exploration'
        api.command('WRITE_MEM SPIRAM 69460 0');write('exploration',[0])
    until(lambda:read('dialogue')==bytes([33]))
    assert read('music_track')==bytes([0x22])
    selected=read('selection')[0];bit=8<<selected;seen=read('owl_seen')[0]
    assert not read('owl_seen')[0]&bit
    pos=read('actors',2);press(16|128|8|2|4,8)
    assert read('actors',2)==pos and read('screen')==bytes([4]) and read('exploration')==b'\0'
    text=json.loads((ROOT/'default/combat/dialogue.json').read_text())[-1]
    assert text['id']=='0C2'
    raw=(ROOT/'default/combat/DIALOG.DAT').read_bytes()
    h=(ROOT/'default/combat/opening.h').read_text()
    boot=int(re.search(r'#define DIALOG_BOOT_BYTES (\d+)U',h)[1])
    assert api.memory('SPIRAM',0x19800,len(raw)-boot)==raw[boot:]
    pages=[]
    for _ in range(60):
        if read('dialogue')==b'\0':break
        page=read('dialogue_page')[0]
        press(256)
        if read('dialogue')==b'\0':break
        if read('dialogue_char')==bytes([32]):
            pages.append(page)
            if page in (0,len(text['pages'])-1):api.screenshot(ROOT/f'default/chain-overworld/post-tail-owl-{page}.png')
        press(0);press(256);press(0)
    assert read('dialogue')==b'\0'
    assert set(pages)==set(range(len(text['pages']))),(pages,len(text['pages']))
    assert read('owl_seen')[0]==seen|bit
    assert read('opening_phase')==bytes([10])
    # Entire 32-pixel wing rectangle must stay below the render deadline.
    from room_pack import read_pack
    from room_assets import rgb555
    from pack_sprites import unpack
    from export_ladx import dac
    source=read_pack((ROOT/'default/rooms/packs/0_D2_00_0.RPK').read_bytes())['parts']
    obj=source['sprites_4bpp'];colors=list(map(dac,rgb555(source['palettes_rgb555'][72:80])))
    background=(ROOT/'default/combat/RD2.DAT').read_bytes()
    oam=bytes([0,248,124,1,0,0,126,1,0,8,126,33,0,16,124,33])
    def pixels():
        tick=int.from_bytes(read('opening_tick',2),'little')
        frame=api.memory('SPIRAM',0x12000,10240);palette=read('live_palette',128)
        expected=[]
        for y in range(80):
            for x in range(72,104):
                v=background[(y//8*20+x//8)*32+(y&7)*4+(x&7)//2];c=v&15 if x&1 else v>>4
                group=background[11520+y//8*20+x//8]
                expected.append(palette[group*16+c])
        if tick<64 and read('opening_phase')==bytes([10]):
            table=oam if tick&8 else bytes([0,0,120,1,0,8,120,33])
            for dy,dx,tile,flags in zip(*[iter(table)]*4):
                left=80+(dx-256 if dx&128 else dx);top=64-tick
                v=unpack(obj[tile*32:(tile+2)*32])
                for y in range(16):
                    for x in range(8):
                        c=v[y*8+(7-x if flags&32 else x)]
                        xx=left+x;yy=top+y
                        if c and 72<=xx<104 and 0<=yy<80:expected[yy*32+xx-72]=colors[c]
        attrs=read('attributes',360)
        actual=[]
        for y in range(80):
            for x in range(72,104):
                v=frame[y*80+x//2];c=v&15 if x&1 else v>>4
                actual.append(palette[(attrs[y//8*20+x//8]&7)*16+c])
        assert actual==expected,('Owl source pixels',tick,next((i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b))
    times=[]
    for _ in range(80):
        start=run('opening_prepare_begin');end=run('opening_prepare_end')
        healthy();pixels()
        if read('opening_phase')==bytes([3]):break
        times.append(end-start)
    assert read('opening_phase')==bytes([3]) and max(times)<212800,max(times)
    raw_room=(ROOT/'default/combat/RD2.DAT').read_bytes()
    assert read('music_track')==raw_room[12407:12408]
    pal=read('live_palette',128)
    for p in range(8):assert pal[p*16+13]==raw_room[11960+p*16+13]
    # Walk back to D3 and re-enter D2: this file's completed event stays gone.
    cross(128,0xd3)
    cross(64,0xd2)
    press(0,8);assert read('dialogue')==b'\0'
    cross(128,0xd3)
    # Restore the return point for the existing dungeon re-entry check.
    write('actors',[96,18,0,8,0,0]);press(0)
    guard=b''.join(api.memory('SRAM',address,count) for address,count in guards)
    untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
    assert untouched>=64,('Post-Tail stack margin',untouched)
    print(f'Post-Tail owl original {len(text["pages"])} pages, departure, music and re-entry passed at {max(times)} cycles',flush=True)
    return {'eligibility_guards_checked':negative_cases,'original_dialogue':'0C2','pages':len(text['pages']),'input_frozen_during_scene':True,
            'original_oam_pixels_and_background_restoration':True,'stack_guard_untouched_bytes':untouched,'departure_worst_cycles':max(times),'session_file_completion_and_native_reentry':True}


def main():
    import hashlib
    from check_tail_chain import run_fixture
    images=[ROOT/'default'/folder for folder in ('chain-overworld','chain-tail')]
    rom=images[0]/'LINKAWAK.UZE';digest=hashlib.sha256(rom.read_bytes()).hexdigest()
    report=run_fixture(images,False,post_tail_owl_fixture=True)
    assert hashlib.sha256(rom.read_bytes()).hexdigest()==digest
    report.update(passed=True,rom_sha256=digest)
    (images[0]/'post-tail-owl-results.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
