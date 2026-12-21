"""Enter the real forest passage through the verified cross-program doorway."""
import json,time,hashlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def check(api,parent):
    from check_tail_chain import linked_symbols
    child=linked_symbols(ROOT/'default/chain-field');s=parent
    def read(n,k=1):return api.memory('SRAM',s[n],k)
    def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
    def run(n):
        api.command(f'RUN_TO {s[n]//2}')
        for _ in range(1000):
            q=api.command('RUN_STATUS')
            if q['paused'] and not q['run_target_active']:return api.command('READ_REGS')['cycle']
            time.sleep(.005)
        raise TimeoutError(n)
    def healthy():
        assert read('live_error')==read('live_missed')==read('chain_error')==b'\0',{n:list(read(n)) for n in ('live_error','live_missed','chain_error','world_room','interior')}
        assert read('music_underruns',2)==bytes(2)
    # Like the room collision fixtures, select only the approach room; the
    # doorway itself uses actual Up input and the resident verified writer.
    run('opening_prepare_end');write('exploration',[1]);write('world_room',[0x61]);write('actors',[144,64,3,8,0,0]);api.command('SET_INPUT 0 128 4');api.frames(8)
    for _ in range(200):
        if read('world_room')==bytes([0x62]) and read('scroll_state')==b'\0':break
        api.frames(4)
    else:raise AssertionError('Forest approach room')
    run('opening_prepare_end');write('exploration',[0]);write('actors',[112,64,1,8,0,0]);api.command('SET_INPUT 0 16 32')
    s=child;program=(ROOT/'default/chain-field/combat.bin').read_bytes()
    for _ in range(180):
        api.frames(20)
        if api.command('READ_REGS')['pc']>=0x7800:continue
        if read('screen')!=b'\4' or read('interior')!=bytes([251]) or read('world_room')!=b'\2' or read('live_enabled')!=b'\1':continue
        run('opening_prepare_end');healthy();assert api.memory('FLASH',0,len(program))==program;break
    else:raise AssertionError(('Forest image did not start',api.command('READ_REGS')))
    assert read('actors',4)[3]==8
    print('Native forest entrance flashed FIELD and restored private cave map/room',flush=True)
    api.screenshot(ROOT/'default/chain-overworld/forest-entry.png')
    guards=[];at=s['__bss_end'];end=api.command('READ_REGS')['sp']-48
    while at<end:
        n=min(end-at,4096-(at&4095),128);guards.append((at&4095,n));at+=n
    for at,n in guards:api.command(f'WRITE_MEM SRAM {at} '+' '.join(['165']*n))
    times=[]
    def tick(mask=0):
        before=(read('world_room'),read('interior'));api.command(f'SET_INPUT 0 {mask} 8');a=run('opening_prepare_begin');b=run('opening_prepare_end');healthy()
        if before==(read('world_room'),read('interior')):times.append(b-a)
    def stand(x,y):
        if not(0<=x<=144 and 0<=y<=112):return False
        p=read('physics',80)
        return all(p[v//16*10+u//16] in (0,2,3,5,6,8,9,10,0x7c,0x7d,0x7e,0x7f) for u,v in ((x+3,y+8),(x+12,y+8),(x+3,y+15),(x+12,y+15)))
    pixel_samples=[]
    def pixels(room):
        count=read('entity_count');enemies=read('actors',42)[6:]
        write('entity_count',[0]);write('invincible',[0]);write('attack',[0]);write('jump_time',[0]);tick()
        raw=(ROOT/f'default/forest/{room:02X}.bin').read_bytes()
        expected=[]
        for y in range(128):
            for x in range(160):
                cell=y//8*20+x//8;v=raw[cell*32+(y&7)*4+(x&7)//2];v=v&15 if x&1 else v>>4
                expected.append(raw[11960+(raw[11520+cell]&7)*16+v])
        a=read('actors',6);g=read('opening_graphic')[0]
        link=(ROOT/'default/combat/BEDROOM.DAT').read_bytes()[12408+g*128:12408+(g+1)*128]
        for y in range(16):
            for x in range(16):
                v=link[y*8+x//2];v=v&15 if x&1 else v>>4
                if v and a[0]+x<160 and a[1]+y<128:expected[(a[1]+y)*160+a[0]+x]={5:0,6:104,7:175}[v]
        frame=api.memory('SPIRAM',0x12000,10240);attrs=read('attributes',360);pal=read('live_palette',128);actual=[]
        for y in range(128):
            for x in range(160):
                v=frame[y*80+x//2];v=v&15 if x&1 else v>>4
                actual.append(pal[(attrs[y//8*20+x//8]&7)*16+v])
        assert actual==expected,('Forest source pixels',room,next((i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b))
        pixel_samples.append(room)
        api.command(f'WRITE_MEM SRAM {s["actors"]+6} '+' '.join(map(str,enemies)))
        write('entity_count',list(count))
    pixels(0xbd)
    # Source-marked boulders push once; crystals require an actual A strike.
    raw=(ROOT/'default/forest/BD.bin').read_bytes();push=raw[12288:12298];cut=raw[18565:18575]
    tests=[]
    for name,mask in (('crystal',cut),('boulder',push)):
        chosen=None
        for cell in (range(79,-1,-1) if name=='crystal' else range(80)):
            if not mask[cell//8]&(1<<(cell&7)):continue
            x=cell%10*16;y=cell//10*16
            for dx,dy,d,button in ((1,0,3,128),(-1,0,2,64),(0,1,0,32),(0,-1,1,16)):
                hx=x-dx*16;hy=y-dy*16
                if stand(hx,hy) and (name=='crystal' or stand(x+dx*16,y+dy*16)):
                    chosen=(cell,x,y,hx,hy,dx,dy,d,button);break
            if chosen:break
        assert chosen,('No native puzzle fixture',name)
        cell,x,y,hx,hy,dx,dy,d,button=chosen
        run('opening_prepare_end');write('actors',[hx,hy,d,8,0,0]);write('attack',[0]);write('jump_time',[0]);write('invincible',[240]);tick()
        if name=='crystal':
            for _ in range(4):
                tick(256)
                if read('physics',80)[cell]==0:break
            assert read('physics',80)[cell]==0,('Crystal sword',cell,list(read('actors',6)),list(read('attack')))
            tick()
        else:
            target=cell+dx+dy*10
            for _ in range(40):
                tick(button)
                if read('physics',80)[cell]==0:break
            assert read('physics',80)[cell]==0 and read('physics',80)[target]==0x60,('Boulder push',cell,target,list(read('actors',6)),list(read('push_ticks')))
            assert not api.memory('SPIRAM',12288+cell//8,1)[0]&(1<<(cell&7))
            for q in range(4):
                c=target//10*40+target%10*2+(q//2)*20+q%2;at=21527+q*33
                assert api.memory('SPIRAM',c*32,32)==raw[at+1:at+33],('Boulder paint',c)
            tick()
        for q in range(4):
            c=cell//10*40+cell%10*2+(q//2)*20+q%2;at=18575+q*33
            assert api.memory('SPIRAM',c*32,32)==raw[at+1:at+33],('Clean cave floor',name,c)
        tests.append(name)
    print('Original crystals cut and one-push boulders restored exact floor/block pixels',flush=True)
    # The source cave has genuine pits. Feather crosses them and an aborted
    # flight returns to takeoff with the normal half-heart cost.
    def pose(x,y):
        run('opening_prepare_end');write('actors',[x,y,1,8,0,0]);write('attack',[0]);write('jump_time',[0]);write('invincible',[240]);tick()
    pose(96,48);tick(273)
    for _ in range(31):tick(16)
    assert read('actors',4)==bytes([96,16,1,8]) and read('jump_time')==b'\0',('Cave Feather',list(read('actors',6)),list(read('jump_time')))
    pose(96,48);tick(273)
    for _ in range(15):tick(16)
    for _ in range(16):tick()
    assert read('actors',4)==bytes([96,48,1,7]) and read('jump_time')==b'\0',('Cave failed landing',list(read('actors',6)))
    print('Native cave Feather pit crossing and failed landing passed',flush=True)
    def edge(x,y,mask,target):
        run('opening_prepare_end');write('actors',[x,y,1,8,0,0]);write('jump_time',[0]);write('attack',[0]);write('invincible',[240])
        for _ in range(80):
            if read('world_room')==bytes([target]) and read('scroll_state')==b'\0':break
            tick(mask)
        else:raise AssertionError(('Cave edge blocked',target,list(read('actors',6)),list(read('physics',80))))
        assert read('interior')==bytes([251])
    edge(64,16,16,1);pixels(0xac) # BD north -> AC
    edge(16,40,64,0);pixels(0xab) # AC west -> AB
    print('Original BD -> AC -> AB cave links passed',flush=True)
    write('actors',[72,108,0,8,0,0]);api.command('SET_INPUT 0 32 24');api.frames(100);run('opening_prepare_end');healthy()
    assert read('interior')==b'\0' and read('world_room')==bytes([0x50])
    write('actors',[128,40,1,8,0,0]);api.command('SET_INPUT 0 16 24');api.frames(100);run('opening_prepare_end');healthy()
    assert read('interior')==bytes([251]) and read('world_room')==b'\0'
    print('Original world 50 exit and native return doorway passed',flush=True)
    edge(128,40,128,1);edge(64,96,32,2)
    print('Reverse AB -> AC -> BD cave links passed',flush=True)
    write('actors',[72,108,0,8,0,0]);api.command('SET_INPUT 0 32 24');api.frames(120);run('opening_prepare_end');healthy()
    assert read('interior')==b'\0' and read('world_room')==bytes([0x62])
    print('Original cave return to world 62 passed',flush=True)
    guard=b''.join(api.memory('SRAM',at,n) for at,n in guards)
    untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard));assert untouched>=64,('Forest stack margin',untouched)
    assert max(times)<212800,max(times)
    return dict(passed=True,source_puzzles=tests,source_background_screens=pixel_samples,world50_exit_and_return=True,stack_guard_untouched_bytes=untouched,verified_field_handoff=True,private_cave_map=11,original_three_room_links=True,world62_backout=True,worst_cycles=max(times))

def main():
    from check_tail_chain import run_fixture
    images=[ROOT/'default'/n for n in ('chain-overworld','chain-tail')];h=hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()
    report=run_fixture(images,False,forest_fixture=True);report['rom_sha256']=h
    assert h==hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()
    (images[0]/'forest-results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
