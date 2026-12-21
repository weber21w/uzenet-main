"""Exercise native No Contest scripts, matchup audio and effect placement."""
import json,re,struct,os
import check_samsho4 as checks
from samsho4_sync import SyncTrace


def exercise(api,symbols):
    sound=json.loads((checks.OUT/'sound-reference.json').read_text())
    header=(checks.OUT/'samsho4_combat_data.h').read_text()
    def table(name):
        return json.loads(re.search(name+r'\[\](?:\[\d+\])* FLASH=(.*);',header)[1].replace('{','[').replace('}',']'))
    def define(file,name):
        return int(re.search(r'#define '+name+r' (\d+)',(checks.OUT/file).read_text())[1])
    frame_table=define('frames.inc','FRAME_TABLE_OFFSET')
    descriptor_stride=define('samsho4_combat_offset.h','SS4_DESCRIPTOR_BYTES')
    pose_bases=json.loads(re.search(r'SS4_POSE_BASES (.*)',(checks.OUT/'samsho4_combat_offset.h').read_text())[1].replace('{','[').replace('}',']'))
    reactions=table('ss4_execution_reactions');casters=table('ss4_execution_clips')
    evidence=json.loads((checks.OUT/'execution-reference.json').read_text())
    from build_samsho4 import ROSTER
    profiles=re.search(r'ss4_profiles\[\] FLASH=\{(.*?)\n\};',header,re.S)[1]
    near=[int(x) for x in re.findall(r'^\s+\{\d+,(\d+),',profiles,re.M)]
    assert len(near)==13,near
    def read(name,size=1):return api.memory('SRAM',symbols[name],size)
    def write(name,values,offset=0):
        api.command(f"WRITE_MEM SRAM {(symbols[name]&4095)+offset} "+' '.join(map(str,values)))
    def pad(port,value,fields=4):
        api.command(f'SET_INPUT {port} {value} {fields}');api.frames(fields+2)
    def tap(port,value):pad(port,0);pad(port,value)
    def scene(menu):
        for _ in range(500):
            api.frames(10)
            assert read('walk_error')[0] in (0,254,255)
            if read('game_menu')==bytes([menu]) and read('walk_ready')==b'\1' and read('walk_error')==b'\0':return
        raise AssertionError(('Scene timeout',menu,{name:list(read(name,size)) for name,size in [('game_menu',1),('walk_ready',1),('walk_error',1),('walk_load_bytes',4),('walk_load_count',2)]},api.command('READ_REGS')))
    scene(2);tap(0,128);tap(0,8);scene(1)
    if os.environ.get("SAMSHO4_FINISH_STACK"):api.command("STACK_PROBE CLEAR")
    def geometry(lane):
        p=read('ss4',106);saved=[p[48],p[101]]
        for i in (0,1):write('ss4',[200],i*53+48)
        api.frames(8);p=read('ss4',106);g=read('game',20)
        owner=lane^1;offset=owner*53+36
        pose=struct.unpack_from('<H',p,offset)[0]
        if g[owner*10+2]!=7 or not p[owner*53+5]&32 or pose==65535:
            owner=lane;offset=owner*53+31;pose=struct.unpack_from('<H',p,offset)[0]
        if pose!=65535:
            dx,dy=struct.unpack_from('<bb',p,offset+2)
            if pose&32768:dy+=256 if dy<0 else -256;pose&=32767
            identity=read('game_opponent' if owner else 'game_player')[0]
            d=api.memory('SPIRAM',frame_table+owner*descriptor_stride+(pose-pose_bases[identity])*14,14)
            width,height=d[3:5];face=g[owner*10+4]
            alternate=int.from_bytes(read('walk_cache',252)[248:252],'little')
            address=int.from_bytes(d[:3],'little')+(alternate if owner else 0)
            if face^bool(d[7]&8):address+=height*(3 if d[7]&16 else width//2)
            if d[7]&16:address|=0x80000000
            selected=read('walk_cache',236)[200+lane*18:218+lane*18]
            assert int.from_bytes(selected[12:16],'little')==address,(lane,owner,pose,address,selected)
            assert selected[16]==width//2,(lane,width,selected)
            camera=read('camera')[0]
            x=int.from_bytes(g[owner*10:owner*10+2],'little',signed=True)
            px=(x+16+(-dx if face else dx)-camera-width//2)&~1
            e=read('walk_effects',12)[lane*6:lane*6+6]
            if -width<px<160:
                assert int.from_bytes(e[:2],'little',signed=True)==camera+max(0,px),(lane,px,e)
                assert e[3]==max(0,-px),(lane,px,e)
                assert e[4]==height,(lane,height,e)
            trails.append(dict(controller=lane,owner=owner,pose=pose,width=width,height=height))
        for i in (0,1):write('ss4',[saved[i]],i*53+48)

    results=[];trails=[];sync=[]
    cases=[(0,int(t)) for t in os.environ.get('SAMSHO4_FINISH_TARGETS',','.join(map(str,range(11)))).split(',')]
    if 'SAMSHO4_FINISH_TARGETS' not in os.environ:
        cases.extend((a,0) for a in range(1,11))
        cases.extend((a,d) for a in (3,10) for d in (2,3,7,10))
    if os.environ.get('SAMSHO4_FINISH_CASES'):
        cases=[tuple(map(int,p.split(':'))) for p in os.environ['SAMSHO4_FINISH_CASES'].split(',')]
    for attacker,target in cases:
        winner=(attacker+target)%2;loser=winner^1
        native=evidence[ROSTER[attacker][0]][ROSTER[target][0]]
        move=native['move'];button=(2,512,256,1)[move&3]
        write('game_player',[target if winner else attacker]);write('game_opponent',[attacker if winner else target])
        tap(0,256);tap(1,256);scene(0)
        write('game_prefight',[0,0]);api.frames(4)
        if os.environ.get('SAMSHO4_FINISH_SYSTEM_PRELUDE')=='1':
            for lane in (0,1):
                cue=sound['common']['NO_CONTEST0']+lane
                original=api.memory('SPIRAM',0x396000+cue*8,8)
                source=0x396000+(sound['count']+1)*8+448+lane*8
                assert api.memory('SPIRAM',source,8)==original
                pad(lane,768,4);pad(lane,0,2);api.frames(120)
                assert api.memory('SPIRAM',source,8)==original
                assert api.memory('SPIRAM',0x396000+cue*8,8)!=original
        origin=35 if winner==0 else 125
        gap=near[attacker]//2+12 if move>=4 else max(8,near[attacker]//2-4)
        write('game',[origin,0],winner*10)
        write('game',[origin+(-gap if winner else gap),0],loser*10)
        write('game',[1],winner*10+9);write('game',[1],loser*10+5)
        api.frames(3);pad(winner,button,3);pad(winner,0,2)
        assert read('ss4',106)[winner*53+45]==18+move,(attacker,target,'Wrong setup slash',move,read('ss4',106))
        # Retain the chosen near/far attack, then put the victim inside its blade.
        write('game',[origin+(-22 if winner else 22),0],loser*10)
        seen_trail=False
        for _ in range(100):
            api.frames(1);game=read('game',20);p=read('ss4',106)
            if not seen_trail and p[winner*53+5]&32:
                seen_trail=True;geometry(winner)
                game=read('game',20);p=read('ss4',106)
            if game[loser*10+5]==0:break
        else:raise AssertionError(('Far C failed',target,game))
        assert game[loser*10+7]==2,(target,'No Contest did not become available',game)
        assert p[loser*53+45]==reactions[target][attacker][0],(attacker,target,p[loser*53+45],reactions[target][attacker])
        api.frames(35)
        facing=read('game',20)[winner*10+4];forward=64 if facing else 128
        for value in (32,0,32,0,16,0,forward,0,forward|256):
            pad(winner,value,3)
        game=read('game',20);p=read('ss4',106)
        assert game[winner*10+2]==28,(target,'Original command failed',game)
        assert p[winner*53+45]==casters[attacker][target],(attacker,target,'Wrong attacker script')
        assert p[loser*53+45]==reactions[target][attacker][1],(attacker,target,'Wrong victim script')
        cue=sound['common']['NO_CONTEST0']+winner
        assert read('audio_sfx_current',2)[winner]==cue
        entry=sound['executions'][attacker][target]
        audio=(checks.OUT/'no-contest-sound.bin').read_bytes()[entry['offset']:entry['offset']+entry['bytes']]
        descriptor=api.memory('SPIRAM',0x396000+cue*8,8)
        address,pairs=struct.unpack_from('<IH',descriptor)
        assert len(audio)==pairs*2 and api.memory('SPIRAM',address,len(audio))==audio,(attacker,target,'Wrong matchup audio')
        # Check dynamic effect geometry and both real framebuffer renderers.
        api.frames(8)
        e=read('walk_effects',12);selected=read('walk_cache',236)[200:236]
        for lane in (0,1):
            if e[lane*6+2]:
                stride=selected[lane*18+16]
                assert 4<=stride<=80 and 8<=e[lane*6+4]<=128,(target,lane,e,selected)
        if target==0 and attacker in (0,2,4,9):
            api.screenshot(checks.OUT/f'no-contest-sync-{attacker}.png')
            trace=SyncTrace(api)
            trace.frames(12)
            sync.append(dict(attacker=attacker,**trace.report(minimum_fields=10)))
        api.screenshot(checks.OUT/f'no-contest-{ROSTER[attacker][0]}-{ROSTER[target][0]}.png')
        api.frames(native['end']-native['begin']+40)
        assert read('game',20)[winner*10+2]==26,(target,'Victory missing after No Contest',read('game',20))
        assert read('audio_sfx_underruns',2)==b'\0\0'
        assert read('audio_music_underruns')==b'\0'
        results.append(dict(attacker=attacker,target=target,controller=winner,facing=facing,cut_clip=reactions[target][attacker][1],attacker_clip=casters[attacker][target],audio_bytes=len(audio),native_trail=seen_trail))
        print('Verified No Contest',attacker,target,winner,flush=True)
        tap(0,4);scene(1)
    stack=None
    if os.environ.get('SAMSHO4_FINISH_STACK'):
        stack=api.command('STACK_PROBE')
        stack['stack_bytes']=0x10ff-stack['minimum_sp']
        stack['gap_bytes']=stack['minimum_sp']+1-(symbols['__bss_end']&65535)
        assert stack['gap_bytes']>=32,stack
    return dict(passed=True,no_contest=results,effect_geometry=trails,sync=sync,stack=stack)


if __name__=='__main__':
    checks.exercise=exercise;checks.main(os.environ.get('SAMSHO4_FINISH_REPORT','effects-finishes-checks.json'))
