"""Enter the authored hideout with the Cello and verify the bundled program."""
import hashlib,json,time
from pathlib import Path
from check_tail_chain import linked_symbols
ROOT=Path(__file__).resolve().parents[1]


def check(api,parent):
    child=linked_symbols(ROOT/'default/chain-hideout');field=linked_symbols(ROOT/'default/chain-field');s=parent
    programs=[(ROOT/f'default/{n}/combat.bin').read_bytes() for n in ('chain-overworld','chain-hideout','chain-field')]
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
        assert read('live_error')==read('live_missed')==read('chain_error')==b'\0',{n:list(read(n)) for n in ('live_error','live_missed','chain_error','actors','world_room','hideout_phase') if n in s}
        assert read('music_underruns',2)==bytes(2)
    def press(mask,n=2):
        api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+2);run('opening_prepare_end');healthy()
    def await_image(which,room):
        nonlocal s
        s=(parent,child,field)[which]
        for _ in range(150):
            api.frames(20)
            if api.command('READ_REGS')['pc']>=0x7800:continue
            if api.memory('FLASH',0,2)!=programs[which][:2]:continue
            if read('screen')!=b'\x04' or read('live_enabled')!=b'\x01' or read('scroll_state')!=b'\0':continue
            if read('world_room')!=bytes([room]):continue
            run('opening_prepare_end');healthy()
            assert api.memory('FLASH',0,len(programs[which]))==programs[which]
            return
        raise AssertionError(('Hideout image',which,room,api.command('READ_REGS')))
    # Skip the long outdoor walk using the same native room-load path as the
    # overworld collision fixtures. Enter the doorway with actual input.
    run('opening_prepare_end');write('exploration',[1]);write('world_room',[0x34]);write('actors',[144,64,3,8,0,0])
    api.command('SET_INPUT 0 128 4');api.frames(8)
    for _ in range(200):
        if read('world_room')==b'\x35' and read('scroll_state')==b'\0':break
        api.frames(4)
    else:raise AssertionError('Hideout approach room')
    run('opening_prepare_end');write('exploration',[0]);write('actors',[96,80,1,8,0,0]);write('jump_time',[0]);write('attack',[0])
    edges=getattr(api,'hideout_edges_fixture',False)
    corrupt=getattr(api,'corrupt_hideout',False)
    if edges or corrupt:
        api.command('SET_INPUT 0 1028 8');api.frames(12);run('opening_prepare_end')
        assert read('link_role')==b'\1'
        write('actors',[96,80,1,8,0,0]);api.command('SET_INPUT 0 16 24');api.frames(40)
        assert read('interior')==b'\0' and read('chain_error')==b'\0'
        assert api.memory('SPIRAM',0x10f10,1)==b'\0'
        assert api.memory('FLASH',0,len(programs[0]))==programs[0]
        api.command('SET_INPUT 0 3076 8');api.frames(12);run('opening_prepare_end')
        assert read('link_role')==b'\0'
        write('actors',[96,80,1,8,0,0])
    if edges:api.command('WRITE_MEM SPIRAM 69459 0 255 0')
    if getattr(api,'bowwow_fixture',False):api.command('WRITE_MEM SPIRAM 69462 3 0 0')
    api.command('SET_INPUT 0 16 24')
    if corrupt:
        for _ in range(100):
            api.frames(20)
            if read('chain_error')==b'\3':break
        else:raise AssertionError('Corrupt hideout image was not rejected')
        assert api.memory('FLASH',0,len(programs[0]))==programs[0]
        assert api.memory('SPIRAM',0x10f10,1)==b'\0'
        assert read('music_underruns',2)==bytes(2) and read('live_missed')==b'\0'
        return dict(corrupt_hideout_rejected_before_flash=True,hideout_connected_entry_rejected=True)
    await_image(1,0)
    if edges:
        assert read('actors',12)[9]==0
        api.command('SET_INPUT 0 0 100');api.frames(100);run('opening_prepare_end');healthy()
        assert read('dialogue')==b'\0'
        def room_next(direction=128):
            target=(read('world_room')[0]+(1 if direction==128 else 3))%4
            write('exploration',[1]);api.command(f'SET_INPUT 0 {direction|8} 8');api.frames(12)
            for _ in range(100):
                if read('world_room')==bytes([target]) and read('scroll_state')==b'\0':break
                api.frames(4)
            else:raise AssertionError(('Hideout debug room',target))
            run('opening_prepare_end');healthy();api.command('SET_INPUT 0 0 4');api.frames(4)
        for _ in range(4):
            room_next();assert all(read('actors',42)[i*6+3]==0 for i in range(1,read('entity_count')[0]+1))
        write('selection',[1]);room_next(64);room_next()
        assert read('actors',12)[9]==2 # This file owns the Cello.
        room_next();assert list(read('actors',30)[9::6])==[2]*4
        room_next();assert read('actors',12)[9]==8
        api.command('WRITE_MEM SPIRAM 69463 1');room_next(64);room_next()
        assert read('actors',12)[9]==0
        api.command('WRITE_MEM SPIRAM 69463 3')
        for _ in range(4):
            room_next();assert all(read('actors',42)[i*6+3]==0 for i in range(1,read('entity_count')[0]+1))
        write('selection',[0]);api.command('SET_INPUT 0 520 8');await_image(0,0x35)
        assert api.memory('SPIRAM',0x10f53,6)==bytes([0,255,0,0,3,0])
        return dict(hideout_connected_entry_rejected=True,pre_cello_empty_rooms=4,
                    selected_file_kidnapping_and_king_clear=True,rescued_empty_rooms=4,
                    exploration_selectors_and_overworld_return=True)
    print('Native hideout entrance and verified child program passed',flush=True)
    if getattr(api,'bowwow_fixture',False):
        api.command('SET_INPUT 0 32 32')
        if getattr(api,'corrupt_field',False):
            for _ in range(100):
                api.frames(20)
                if read('chain_error')==b'\3':break
            else:raise AssertionError('Corrupt post-rescue program was not rejected')
            assert api.memory('FLASH',0,len(programs[1]))==programs[1]
            assert api.memory('SPIRAM',0x10f10,1)==b'\0'
            assert api.memory('SPIRAM',0x10f56,3)==bytes([3,0,0])
            assert read('live_missed')==b'\0' and read('music_underruns',2)==bytes(2)
            return dict(corrupt_post_rescue_image_rejected_before_flash=True)
        await_image(2,0x35)
        from check_bowwow import check as check_bowwow
        return check_bowwow(api,s)
    guards=[];at=s['__bss_end'];end=api.command('READ_REGS')['sp']-48
    while at<end:
        n=min(end-at,4096-(at&4095),128);guards.append((at&4095,n));at+=n
    for at,n in guards:api.command(f'WRITE_MEM SRAM {at} '+' '.join(['165']*n))
    api.screenshot(ROOT/'default/chain-overworld/hideout-entry.png')
    timings=[]
    def tick(mask=0):
        before=(read('world_room'),read('dialogue'))
        api.command(f'SET_INPUT 0 {mask} 8');a=run('opening_prepare_begin');b=run('opening_prepare_end')
        try:healthy()
        except AssertionError:
            print('Hideout bad field cycles',b-a,'tiles',list(read('live_count')),'previous',list(read('previous_count')),flush=True);raise
        if before==(read('world_room'),b'\0') and read('dialogue')==b'\0':timings.append(b-a)
    def dismiss():
        pages=set()
        for _ in range(60):
            if read('dialogue')==b'\0':return sorted(pages)
            pages.add(read('dialogue_page')[0]);press(256);press(0)
        raise AssertionError('Hideout dialogue')
    def wait(test,n=200):
        for _ in range(n):
            if test():return
            tick()
        raise AssertionError({k:list(read(k,6 if k=='actors' else 1)) for k in ('world_room','actors','dialogue','hideout_phase','hideout_step','hideout_timer')})
    def actor(i):return list(read('actors',42)[i*6:i*6+6])
    def putactor(i,v):api.command(f'WRITE_MEM SRAM {s["actors"]+i*6} '+' '.join(map(str,v)))
    def pose(x,y,d=0):
        putactor(0,[x,y,d,8,0,0]);write('attack',[0]);write('jump_time',[0]);write('invincible',[0]);tick()
    def strike(i,flank=True):
        e=actor(i);e[2]=0 if flank else 2;e[5]=32;putactor(i,e)
        write('hideout_hurt',[0]*6);pose(max(0,e[0]-20),e[1],3)
        hp=actor(i)[3]
        for _ in range(4):
            tick(256)
            if int.from_bytes(read('previous_buttons',2),'little')&256:break
        assert actor(i)[3]==(hp-1 if flank else hp),('Hideout sword hit',i,hp,actor(i),actor(0),{k:list(read(k,2 if k=='previous_buttons' else 1)) for k in ('attack','jump_time','previous_buttons','dialogue','swords','selection')})
        tick();return actor(i)[3]
    def cross(mask,room):
        for _ in range(100):
            if read('world_room')==bytes([room]) and read('scroll_state')==b'\0':run('opening_prepare_end');healthy();return
            api.command(f'SET_INPUT 0 {mask} 4');api.frames(6)
        raise AssertionError(('Hideout room edge',room,actor(0)))
    def crowded():
        saved=read('actors',42);count=read('entity_count');clk=read('opening_tick',2)
        peaks=[];case=0
        for airborne in (False,True):
            for oy in range(8):
                for ox in range(8):
                    values=[80+ox,80+oy,0,8,0,0]
                    for x,y,d in ((16,24,0),(64,24,1),(112,24,2),(16,72,3)):
                        values.extend([x+ox,y+oy,d,2,11,255])
                    for x,y,d in ((112,80,2),(128,80,3)):values.extend([x+ox,y+oy,d,1,12,0])
                    write('actors',values);write('entity_count',[6]);write('hideout_hurt',[0]*6)
                    write('opening_tick',[0,0]);write('jump_time',[16 if airborne else 0]);write('attack',[15]);write('invincible',[0])
                    try:tick()
                    except Exception:
                        print('Crowded hideout failure',airborne,ox,oy,'tiles',list(read('live_count')),flush=True);raise
                    pixels();case+=1;peaks.append(timings[-1]);assert timings[-1]<212800,('Hideout render budget',case,timings[-1])
        write('actors',saved);write('entity_count',count);write('opening_tick',clk);write('jump_time',[0]);write('attack',[0]);tick()
        print('Hideout crowded ground/air sword and six enemy/projectile slots passed',case,max(peaks),flush=True)
        return case,max(peaks)
    metadata=json.loads((ROOT/'default/hideout/manifest.json').read_text())
    source_link=(ROOT/'default/combat/BEDROOM.DAT').read_bytes();source_action=(ROOT/'default/combat/ACTION.DAT').read_bytes();samples=0
    def pixels():
        nonlocal samples
        room=read('world_room')[0];m=metadata['rooms'][room];raw=bytearray((ROOT/f'default/hideout/{m["room"]:02X}.bin').read_bytes())
        ph=read('physics',80)
        for i,(cell,closed,opened) in enumerate(m['doors']):
            offset=12408+(i+(len(m['doors']) if ph[cell]==0 else 0))*132
            for q in range(4):
                c=cell//10*40+cell%10*2+(q//2)*20+q%2
                at=offset+q*33;raw[11520+c]=raw[at];raw[c*32:(c+1)*32]=raw[at+1:at+33]
        expected=[0]*20480
        for y in range(128):
            for x in range(160):
                c=(y//8*20+x//8);v=raw[c*32+(y&7)*4+(x&7)//2];v=v&15 if x&1 else v>>4
                expected[y*160+x]=raw[11960+raw[11520+c]*16+v]
        def graphic(x0,y0,g):
            at=12408+g*128 if g<48 else 18707+(g-48)*128
            frame=source_action[(g-69)*128:(g-68)*128] if g>=69 else source_link[at:at+128]
            assert len(frame)==128,g
            for y in range(16):
                for x in range(16):
                    v=frame[y*8+x//2];v=v&15 if x&1 else v>>4
                    if v and 0<=x0+x<160 and 0<=y0+y<128:
                        expected[(y0+y)*160+x0+x]={5:0,6:104,7:175}.get(v,raw[11960+v])
        phase=read('hideout_phase')[0];tickno=int.from_bytes(read('opening_tick',2),'little');lift=read('hideout_lift')[0]
        for i in range(read('entity_count')[0]):
            e=actor(i+1)
            if not e[3] or read('hideout_hurt',6)[i]&4:continue
            if e[4]==12:graphic(e[0],e[1],59+e[2]);continue
            assert e[4] in (11,20,228,109),('Pixel sample actor',e)
            pose=e[2]*2+((tickno>>3)&1)
            if e[4]==228:
                pose=(12 if phase==3 else 4 if phase==2 else 2 if phase==1 else 0)+((tickno>>3)&1)
                if e[2]==2 and pose<6:pose+=6
            elif e[4]==109:pose=(tickno>>4)&1
            for x,y,c in m['source_poses'][pose]['ink']:
                x+=e[0];y+=e[1]-(lift if e[4]==228 else 0)
                if 0<=x<160 and 0<=y<128:expected[y*160+x]=c
        a=actor(0);attack=read('attack')[0];jump=read('jump_time')[0]
        y=a[1]
        if jump:
            t=jump&63;y=max(0,y-t*(32-t)//32)
        if attack:
            import re
            text=(ROOT/'default/combat/opening.h').read_text().split('swing_frames[][6] PROGMEM=',1)[1].split(';',1)[0]
            poses=[list(map(int,re.findall(r'-?\d+',v))) for v in re.findall(r'\{([^{}]+)\}',text)]
            f=poses[a[2]*3+(0 if attack>11 else 1 if attack>8 else 2)]
            for i in range(2):graphic(max(0,min(144,a[0]+f[2+i*2])),max(0,min(112,y+f[3+i*2])),f[i])
        elif not read('invincible')[0]&4:graphic(a[0],y,read('opening_graphic')[0])
        frame=api.memory('SPIRAM',0x12000,10240);pal=read('live_palette',128);attrs=read('attributes',360);actual=[]
        for y in range(128):
            for x in range(160):
                v=frame[y*80+x//2];v=v&15 if x&1 else v>>4
                actual.append(pal[(attrs[y//8*20+x//8]&7)*16+v])
        assert actual==expected,('Hideout source pixels',room,phase,next((i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b))
        samples+=1
    def sample_poses():
        room=read('world_room')[0];saved=read('actors',42);count=read('entity_count');clk=read('opening_tick',2)
        fields=('hideout_phase','hideout_timer','hideout_intro','hideout_dx','hideout_jump','hideout_lift')
        saved_fields={k:read(k) for k in fields}
        for poseid in range(len(metadata['rooms'][room]['poses'])):
            typ=(20,11,228,109)[room];left=6<=poseid<12 if typ==228 else poseid//2==2
            putactor(0,[32 if left else 128,96,0,8,0,0]);putactor(1,[80,48,2 if left else 3 if typ==228 else poseid//2,8 if typ==228 else 2,typ,32])
            write('entity_count',[1]);write('attack',[0]);write('jump_time',[0]);write('invincible',[0]);write('hideout_hurt',[0]*6)
            write('hideout_intro',[1]);write('hideout_timer',[255]);write('hideout_jump',[0]);write('hideout_lift',[0]);write('hideout_dx',[255 if left else 1])
            write('hideout_phase',[3 if poseid>=12 else 2 if poseid%6>=4 else 1 if poseid%6>=2 else 0])
            write('opening_tick',[8 if poseid&1 else 0,0]);tick();pixels()
        write('actors',saved);write('entity_count',count);write('opening_tick',clk)
        for k,v in saved_fields.items():write(k,v)
        write('hideout_hurt',[0]*6);write('attack',[0]);tick()
    # Original guard message and native sword shield response.
    wait(lambda:read('dialogue')==bytes([254]));guard_pages=dismiss()
    assert actor(1)[4]==20 and actor(1)[3]==2
    sample_poses()
    strike(1,False);assert actor(1)[3]==2
    strike(1);wait(lambda:read('hideout_hurt')[0]==0)
    strike(1);wait(lambda:read('hideout_step')==bytes([6]))
    assert api.memory('SRAM',s['physics']+1,2)==bytes(2)
    print('Hideout guard message, frontal shield, two sword hits and north shutter passed',flush=True)
    pose(24,32,1);cross(16,1)
    assert read('entity_count')[0]>=4
    assert all(actor(i)[4]==11 for i in range(1,5))
    pose(24,88,1);wait(lambda:read('hideout_step')==bytes([5]))
    sample_poses()
    crowd_cases,crowd_peak=crowded()
    for i in range(1,5):
        assert actor(i)[3]==2
        strike(i);wait(lambda:read('hideout_hurt',6)[i-1]==0)
        strike(i)
    wait(lambda:read('hideout_step')==bytes([10]))
    assert api.memory('SRAM',s['physics']+39,1)==api.memory('SRAM',s['physics']+49,1)==b'\0'
    print('Four authored Moblins, arrows and east shutter passed',flush=True)
    pose(120,48,3);cross(128,2)
    pose(40,56,3);wait(lambda:read('dialogue')==bytes([254]));king_pages=dismiss()
    assert actor(1)[4]==228 and actor(1)[3]==8
    sample_poses()
    print('King Moblin room and original challenge message passed',flush=True)
    api.screenshot(ROOT/'default/chain-overworld/hideout-king.png')
    # Armor before the wall stun. The same sword input must now clink.
    e=actor(1);pose(e[0]-24,e[1],3);write('hideout_phase',[1]);write('hideout_timer',[48]);hp=e[3]
    for _ in range(4):
        tick(256)
        if int.from_bytes(read('previous_buttons',2),'little')&256:break
    assert actor(1)[3]==hp,'King armor did not reject the sword'
    hits=0;charges=0
    while hits<8:
        pose(72,104,1)
        for _ in range(400):
            # Shield the arrows, then use the acquired Feather through a charge.
            phase=read('hideout_phase')[0]
            if phase==3:break
            if phase==2 and read('jump_time')==b'\0':
                tick(257);tick(256);tick(0)
            else:tick(1)
        else:raise AssertionError(('King did not hit a wall',actor(1),list(read('hideout_phase'))))
        charges+=1
        while hits<8 and read('hideout_phase')==b'\3' and read('hideout_timer')[0]>12:
            e=actor(1);pose(e[0]+(24 if e[0]<72 else -24),e[1],2 if e[0]<72 else 3)
            # Preserve the actual wall stun and hit cooldown; only place Link
            # at sword range, as in the other native combat stress fixtures.
            for _ in range(4):
                tick(256)
                if int.from_bytes(read('previous_buttons',2),'little')&256:break
            hits+=1
            expected=8-hits if hits<8 else 255
            assert actor(1)[3]==expected,('King stun sword damage',hits,actor(1),list(read('hideout_phase')))
            if hits<8:
                wait(lambda:read('hideout_hurt',6)[0]==0)
            tick()
        if hits<8:wait(lambda:read('hideout_phase')!=b'\3')
    wait(lambda:read('hideout_death')==b'\1')
    e=actor(1);putactor(0,[max(0,e[0]-20),e[1],3,8,0,0]);write('attack',[15]);tick()
    assert actor(1)[3]==0,'A final death-frame sword hit resurrected the King'
    assert api.memory('SPIRAM',0x10f56,3)==bytes([1,0,0])
    wait(lambda:read('hideout_step')==bytes([10]))
    print('King armor, real wall charges, eight sword hits and defeat passed',flush=True)
    pose(120,48,3);cross(128,3)
    assert actor(1)[4]==109 and actor(1)[3]==1
    sample_poses()
    pose(112,48,1);wait(lambda:read('dialogue')==bytes([254]));rescue_pages=dismiss()
    assert api.memory('SPIRAM',0x10f56,3)==bytes([3,0,0])
    print('Original Bow-Wow rescue message and selected-file flag passed',flush=True)
    # Walk back through the cleared King room, then the gauntlet and entry.
    pose(16,48,2);cross(64,2);assert actor(1)[3]==0
    pose(16,48,2);cross(64,1);assert all(actor(i)[3]==0 for i in range(1,5))
    pose(24,96,0);cross(32,0);assert actor(1)[3]==0
    pose(72,96,0);api.command('SET_INPUT 0 32 32')
    # Pause at the actual flash-writer entry, before the next program clears
    # SRAM, to include the verified-transition call stack in the canary.
    api.command('RUN_TO 30744')
    for _ in range(1000):
        q=api.command('RUN_STATUS')
        if q['paused'] and not q['run_target_active']:break
        time.sleep(.005)
    else:raise AssertionError('Hideout return never reached flash writer')
    guard=b''.join(api.memory('SRAM',at,n) for at,n in guards)
    untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
    assert untouched>=64,('Hideout stack margin',untouched)
    await_image(2,0x35)
    assert api.memory('SPIRAM',0x10f56,3)==bytes([3,0,0])
    print('Hideout cleared rooms and verified overworld return preserved rescue state',flush=True)
    from check_bowwow import check as check_bowwow
    follower=check_bowwow(api,s)
    # Restore the Tail Cave return point for the integrated Cello re-entry check.
    write('exploration',[1]);write('world_room',[0xd2]);write('actors',[144,64,3,8,0,0])
    api.command('SET_INPUT 0 128 4');api.frames(8)
    for _ in range(200):
        if read('world_room')==bytes([0xd3]) and read('scroll_state')==b'\0':break
        api.frames(4)
    else:raise AssertionError('Hideout return to Tail Cave approach')
    run('opening_prepare_end');write('exploration',[0]);write('actors',[96,18,0,8,0,0]);write('jump_time',[0]);write('attack',[0]);tick()
    return dict(passed=True,native_entrance=True,overworld_follower=follower,verified_program_bytes=len(programs[1]),
                guard_message_pages=guard_pages,guard_frontal_shield_and_two_hits=True,
                king_wall_charges=charges,king_stun_hits=hits,rescue_pages=rescue_pages,
                selected_file_rescue_and_cleared_native_reentry=True,source_pixel_samples=samples,
                crowded_cases=crowd_cases,crowded_source_pixel_samples=crowd_cases,crowded_worst_cycles=crowd_peak,stack_guard_untouched_bytes=untouched,
                four_moblin_room_and_native_shutter=True,king_message_pages=king_pages,
                worst_cycles=max(timings))


def main():
    from check_tail_chain import run_fixture
    images=[ROOT/'default'/n for n in ('chain-overworld','chain-tail')]
    digest=hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()
    report=run_fixture(images,False,hideout_fixture=True);report['rom_sha256']=digest
    assert hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()==digest
    (images[0]/'hideout-results.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
