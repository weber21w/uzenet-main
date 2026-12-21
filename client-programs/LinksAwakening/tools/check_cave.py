"""Solve the new cave with real movement, sword cuts and sustained block pushes."""
import json,time
from collections import deque
from test_scanout import symbols
from export_audio import ROOM_MUSIC

def check(api,out):
    s=symbols('combat');raw=(out/'I07.DAT').read_bytes()
    music_walk_corrections=[]
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v,offset=0):api.command(f'WRITE_MEM SRAM {s[n]+offset} '+' '.join(map(str,v)))
    def run_to(n):
        api.command(f'RUN_TO {s[n]//2}')
        for _ in range(300):
            state=api.command('RUN_STATUS')
            if state['paused'] and not state['run_target_active']:return api.command('READ_REGS')['cycle']
            time.sleep(.005)
        raise TimeoutError(n)
    def press(mask,n=1,wait=3):
        api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+wait)
        for _ in range(80):
            assert not read('live_error'),('Cave error',read('live_error'))
            if read('live_enabled'):break
            api.frames(10)
        assert read('live_enabled')
    def walk(goal):
        # The chest re-check can start a normal sword swing. Movement is
        # deliberately locked until it finishes; do not count those frames.
        if read('attack'):press(0,2,16)
        ph=api.memory('SRAM',s['physics'],80);start=tuple(api.memory('SRAM',s['actors'],2))
        q=deque([start]);prev={start:None}
        while q:
            p=q.popleft()
            if p==goal:break
            for mask,dx,dy in ((16,0,-1),(32,0,1),(64,-1,0),(128,1,0)):
                x,y=p[0]+dx,p[1]+dy
                if not (0<=x<=144 and 0<=y<=112):continue
                if any(ph[yy//16*10+xx//16] not in (0,2,3,5,6,8,9,10,124,125) for xx in (x+3,x+12) for yy in (y+8,y+15)):continue
                if (x,y) not in prev:prev[x,y]=(p,mask);q.append((x,y))
        assert goal in prev,('Cave path',start,goal)
        keys=[];p=goal
        while prev[p]:p,k=prev[p];keys.append(k)
        groups=[]
        for k in reversed(keys):
            if groups and groups[-1][0]==k:groups[-1][1]+=1
            else:groups.append([k,1])
        steps=[]
        for k,n in groups:
            before=list(api.memory('SRAM',s['actors'],2));track=read('music_track');press(k,n)
            after=list(api.memory('SRAM',s['actors'],2))
            axis=0 if k in (64,128) else 1;direction=-1 if k in (16,64) else 1
            target=before[axis]+n*direction
            if after[axis]!=target and read('music_track')!=track:
                # A fanfare-to-area track load yields a few Vsyncs. Its input
                # timer counts those fields even though Link is not walking.
                # Keep holding the same real input until the planned endpoint.
                remaining=(target-after[axis])*direction
                assert after[1-axis]==before[1-axis] and 0<remaining<=4,(before,after,target,track,read('music_track'))
                music_walk_corrections.append(dict(source_track=track,target_track=read('music_track'),fields=remaining))
                press(k,remaining)
            steps.append(dict(input=k,frames=n,before=before,after=list(api.memory('SRAM',s['actors'],2)),attack=read('attack'),dialogue=read('dialogue')))
        assert tuple(api.memory('SRAM',s['actors'],2))==goal,('Cave walk',goal,list(api.memory('SRAM',s['actors'],2)),steps)
    def patch(object,offset):
        first=object//10*40+object%10*2
        for i in range(4):
            cell=first+i//2*20+i%2;p=raw[offset+i*33:offset+(i+1)*33]
            assert api.memory('SPIRAM',cell*32,32)==p[1:],('Cave patch',object,i)
            assert api.memory('SPIRAM',11520+cell,1)==p[:1]
    assert read('world_room')==0x62 and not read('interior')
    write('entity_count',[0]);write('actors',[112,52,1,6,0,0]);press(16,4,150)
    assert read('interior')==7 and read('opening_music')==raw[ROOM_MUSIC],{n:read(n) for n in ('interior','opening_music','world_room','exploration','dialogue','live_error','opening_phase')}
    assert [api.memory('SRAM',s['actors']+i*6+4,1)[0] for i in range(1,5)]==[25]*4
    # Worst event frame: four unaligned flying bats, Link's sword, and both
    # halves of a block move. Reload afterwards so the puzzle uses real input.
    write('entity_count',[0]);write('actors',[81,105,3,6,0,0]);api.frames(3)
    timing=[]
    for frame in range(64):
        write('actors',[81,105,3,6,0,0,9,25,0,1,25,64,41,57,0,1,25,64,105,9,0,1,25,64,121,89,0,1,25,64])
        write('entity_count',[4]);write('attack',[12]);write('invincible',[0])
        write('block_from',[44 if frame&1 else 45]);write('blocks',[45 if frame&1 else 44]);write('block_pending',[0])
        begin=run_to('opening_prepare_begin');end=run_to('opening_prepare_end');deadline=run_to('live_render')
        timing.append(dict(cycles=(end-begin)&0xffffffff,budget=(deadline-begin)&0xffffffff,tiles=read('live_count')))
        assert not read('live_error') and not read('live_missed'),('Cave stress',frame,read('live_error'),read('live_missed'))
    worst=max(timing,key=lambda t:t['cycles']);print('Cave event timing',worst,flush=True)
    assert all(t['cycles']<t['budget']<220000 for t in timing),worst
    write('entity_count',[0]);write('attack',[0]);write('actors',[72,95,0,6,0,0]);press(32,2,150);press(16,2,150)
    assert read('interior')==7
    # Original placement and normal bat flight run before isolating combat.
    api.frames(40);api.screenshot(out/'keese-cave.bmp')
    write('entity_count',[1]);write('actors',[112,64,0,6,0,0,32,32,0,1,25,96]);api.frames(20)
    assert api.memory('SRAM',s['actors']+6,1)[0]>32,'Keese flight blocked by room solids'
    write('actors',[96,80,1,6,0,0,96,64,0,1,25,60]);write('attack',[0]);press(256)
    assert api.memory('SRAM',s['actors']+9,1)==b'\0','Keese sword hit'
    write('attack',[0]);press(0);write('invincible',[0]);write('actors',[96,80,1,6,0,0,104,80,0,1,25,60]);api.frames(3)
    assert api.memory('SRAM',s['actors']+3,1)==b'\5','Keese damage'
    # Solve from the real entrance, with enemies removed to isolate geometry.
    write('entity_count',[0]);write('actors',[72,96,0,6,0,0]);write('attack',[0]);write('invincible',[0]);api.frames(3)
    walk((96,56));press(64,1);press(256);api.frames(16)
    smash=next(i for i,e in enumerate(json.loads((out/'sfx.json').read_text())) if e['name']=='SMASH')
    assert api.memory('SRAM',s['sfx_id']+2,1)==bytes([smash]),'Original crystal-smashing effect missing'
    assert api.memory('SRAM',s['physics']+45,1)==b'\0';patch(45,18575)
    walk((48,16))
    for object,y in ((23,16),(33,32),(43,48)):
        if y!=16:walk((48,y))
        press(32,1);press(256);api.frames(16)
        assert api.memory('SRAM',s['physics']+object,1)==b'\0',('Crystal cut',object)
        patch(object,18575)
    walk((51,56));press(128,18)
    assert read('blocks')==45 and read('blocks_used')&1,'Block did not push into cleared floor'
    assert api.memory('SRAM',s['physics']+44,2)==bytes([0,raw[11880+44]])
    patch(44,18575);patch(45,21527)
    walk((64,64));press(16);slot=read('selection');expected_wallets=bytearray(api.memory('SRAM',s['wallets'],6));expected_wallets[slot*2:slot*2+2]=(50).to_bytes(2,'little')
    press(256);api.frames(10)
    assert read('dialogue')==14 and read('cave_chests')&(1<<slot)
    assert int.from_bytes(api.memory('SRAM',s['wallets']+slot*2,2),'little')==50
    assert api.memory('SRAM',s['wallets'],6)==expected_wallets,'Chest altered another file wallet'
    for _ in range(30):
        if not read('dialogue'):break
        press(256)
    assert not read('dialogue');patch(34,21395)
    api.screenshot(out/'cave-solved.bmp')
    press(256);assert not read('dialogue') and int.from_bytes(api.memory('SRAM',s['wallets']+slot*2,2),'little')==50
    walk((72,95));press(32,2,150)
    assert not read('interior') and read('world_room')==0x62
    press(16,2,150);assert read('interior')==7
    patch(34,21395)
    assert read('blocks')==44 and not read('blocks_used'),'Blocks did not reset on re-entry'
    assert api.memory('SRAM',s['physics']+45,1)==raw[11925:11926],'Crystals did not reset'
    write('entity_count',[0]);walk((72,95));press(32,2,150)
    assert not read('live_error') and not read('live_missed')
    result=dict(passed=True,keese_flight=True,keese_combat=True,crystals_cut=4,block_push=True,chest_rupees=50,chest_once=True,room_reset=True,return_warp=True,event_timing=worst,event_frames=len(timing),music_change_walk_corrections=music_walk_corrections)
    (out/'cave-results.json').write_text(json.dumps(result,indent=2));return result
