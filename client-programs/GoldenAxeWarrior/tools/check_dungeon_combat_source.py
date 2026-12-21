"""Execute original dungeon appearance, movement and room-clear rewards."""
import json,os,subprocess
from build import ROOT,BUILD,tool
from rom_machine import SmsProbe
from check_loot_source import call
from check_river_grove_source import run,place

def check():
    reference=bytearray();p=SmsProbe.load('lab1-room-212')
    # Read the source movement descriptor through its actual type table.
    p.write(0xffff,2);descriptor=int.from_bytes(p.mem[0x98f9:0x98fb],'little')
    assert descriptor==0x87cd and p.mem[descriptor]==32
    velocities=[]
    for d in range(4):
        q=SmsProbe.load('lab1-room-212')
        for at in range(0xc630,0xc900):q.write(at,0)
        place(q,40,144)
        for off,value in [(1,8),(4,32),(5,0),(6,0),(10,d),(16,0),(17,112),(18,0),(19,128)]:q.write(0xc600+off,value)
        q.write(0xffff,2);q.cpu.ix=0xc600;q.cpu.hl=descriptor;call(q,0x48d0)
        velocities.append((int.from_bytes(q.mem[0xc616:0xc618],'little',signed=True),int.from_bytes(q.mem[0xc614:0xc616],'little',signed=True)))
        for age in range(32):
            call(q,0x26b6);reference.extend((q.mem[0xc613],q.mem[0xc611]))
    assert velocities==[(0,-64),(0,64),(-64,0),(64,0)],velocities
    chase=[]
    for x,y in [(200,112),(40,112),(128,144),(128,40),(152,136),(104,88)]:
        q=SmsProbe.load('lab1-room-212');place(q,x,y)
        q.write(0xc613,128);q.write(0xc611,112);q.write(0xc60a,3);q.cpu.ix=0xc600;call(q,0x4a15)
        chase.extend((x,y,q.mem[0xc60a]))
    q=SmsProbe.load('lab1-room-212')
    for at in range(0xc600,0xc900):q.write(at,0)
    for off,value in [(0,67),(24,6),(25,4),(3,43)]:q.write(0xc600+off,value)
    for age in range(1024):
        run(q,0,1)
        if q.mem[0xc601]==2:break
    else:raise AssertionError('No type-67 appearance')
    ages=0
    while q.mem[0xc601]==2:
        assert not q.mem[0xc61b] and not q.mem[0xc61c]
        ages+=1;run(q,0,1)
    assert ages==30,ages
    for kind,name,hp,damage,flags in [(71,'lab1-room-132',2,2,35),(95,'lab1-room-147',6,8,43)]:
        q=SmsProbe.load(name);assert q.mem[0xc600]==kind and q.mem[0xc618]==hp and q.mem[0xc619]==damage
        for at in range(0xc600,0xc900):q.write(at,0)
        for off,value in [(0,kind),(24,hp),(25,damage),(3,flags)]:q.write(0xc600+off,value)
        for age in range(1024):
            run(q,0,1)
            if q.mem[0xc601]==2:break
        else:raise AssertionError(('No common appearance',kind))
        count=0
        while q.mem[0xc601]==2:
            assert not q.mem[0xc61b] and not q.mem[0xc61c];count+=1;run(q,0,1)
        assert count==30,(kind,count)
        if kind==95:assert bytes(q.mem[0xc61b:0xc61d])==b'\5\5'
    rewards={}
    for room in (147,164,197,229):
        q=SmsProbe.load('lab1-room-'+str(room))
        if room in (147,164):
            assert list(q.mem[0xc600:0xc690:48])==[95]*3
            assert [q.mem[at+24] for at in range(0xc600,0xc690,48)]==[6]*3
        # Inject pending lethal damage; leave the source death animation,
        # count decrement, room script and reward allocator unmodified.
        for at in range(0xc600,0xc780,48):
            if not q.mem[at]:continue
            for off,value in [(24,1),(29,2),(30,0),(31,0xc3),(6,0),(26,0)]:q.write(at+off,value)
        run(q,0,220)
        rewards[room]=[q.mem[a] for a in range(0xc4b0,0xc600,48) if q.mem[a]]
        assert q.mem[0xc0a2]==128
        assert (14 in rewards[room])==(room!=164)
    bat_motion=bytearray()
    for heading in range(8):
        q=SmsProbe.load('lab1-room-132')
        for at in range(0xc630,0xc900):q.write(at,0)
        place(q,40,144)
        for off,value in [(1,6),(4,7),(5,0),(6,0),(16,0),(17,80),(18,0),(19,128),(32,heading)]:q.write(0xc600+off,value)
        at=0x4f1c+heading*5
        for i,value in enumerate(bytes(q.mem[at:at+5])):
            q.write(0xc600+(20+i if i<4 else 10),value)
        for age in range(7):call(q,0x26b6);bat_motion.extend((q.mem[0xc613],q.mem[0xc611]))
    path=BUILD/'dungeons/lab1/guard-motion.bin';path.write_bytes(reference+bytes(chase)+bat_motion)
    bizarrian_motion=bytearray()
    for d in range(4):
        q=SmsProbe.load('lab1-room-147')
        for at in range(0xc630,0xc900):q.write(at,0)
        place(q,40,144)
        for off,value in [(1,8),(4,16),(5,0),(6,0),(10,d),(16,0),(17,112),(18,0),(19,128)]:q.write(0xc600+off,value)
        q.write(0xffff,2);q.cpu.ix=0xc600;q.cpu.hl=0x85d9;call(q,0x48d0)
        assert q.mem[0xc604]==16
        for age in range(16):call(q,0x26b6);bizarrian_motion.extend((q.mem[0xc613],q.mem[0xc611]))
    choices=bytearray();q=SmsProbe.load('lab1-room-147');q.rom=bytearray(q.rom);at=2*0x4000+0xa601-0x8000
    assert q.rom[at:at+2]==b'\xed\x5f'
    for seed in range(16):
        random=(seed*109+89)&15;q.rom[at:at+2]=bytes([0x3e,random]);q.remap();q.write(0xffff,2)
        for x in (-24,-23,0,23,24):
            for y in (-24,-23,0,23,24):
                for off,value in [(1,8),(4,0),(10,3),(17,96),(19,128)]:q.write(0xc600+off,value)
                place(q,128+x,96+y);q.cpu.ix=0xc600;call(q,0xa5fc)
                choices.extend((seed,128+x,96+y,{4:0,6:2,10:3}[q.mem[0xc601]]))
    reversals=bytearray()
    for d in range(4):
        q.write(0xc60a,d);q.write(0xc60b,3);q.cpu.ix=0xc600;call(q,0xa5b2);reversals.append(q.mem[0xc60a]);assert q.mem[0xc60a]==d^1
    path.write_bytes(path.read_bytes()+bizarrian_motion+choices+reversals)
    exe=BUILD/'dungeons/lab1/test_guard.exe'
    subprocess.run([os.environ.get('CC','gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror','-I'+str(ROOT),str(ROOT/'tests/test_dungeon_guard.c'),str(ROOT/'game/dungeon_combat.c'),'-o',str(exe)],check=True)
    subprocess.run([str(exe),str(path)],check=True)
    coop_exe=exe.with_name('test_dungeon_coop.exe')
    subprocess.run([os.environ.get('CC','gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror','-DGAW_DUNGEON_COMBAT=1','-I'+str(ROOT),*[str(ROOT/n) for n in ('tests/test_dungeon_coop.c','game/coop.c','game/core.c','game/dungeon_combat.c','game/render.c','storage/assets.c','storage/music.c')],'-o',str(coop_exe)],check=True)
    subprocess.run([str(coop_exe)],check=True)
    hitboxes=bytearray()
    for mode in range(5):
        q=SmsProbe.load('field')
        for at in range(0xc300,0xc900):q.write(at,0)
        axe=mode!=0;receiver=0xc600 if axe else 0xc300
        for at,value in [(0xc300,2),(0xc303,2),(0xc313,136),(0xc311,112),(0xc600,71),(0xc603,2),(0xc046,16 if axe else 0),(0xc02f,0)]:q.write(at,value)
        q.write(receiver+27,46 if axe else 5);q.write(0xc31c if axe else 0xc61c,9+mode if axe else 46)
        for y in range(-40,41):
            for x in range(-40,41):
                q.write(0xc613,136+x);q.write(0xc611,112+y);q.write(receiver+29,0);q.cpu.ix=receiver;call(q,0x2346);hitboxes.append(bool(q.mem[receiver+29]))
    hit_path=path.with_name('bat-hitboxes.bin');hit_path.write_bytes(hitboxes);hit_exe=exe.with_name('test_bat_hitboxes.exe')
    subprocess.run([os.environ.get('CC','gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror','-DGAW_DUNGEON_COMBAT=1','-I'+str(ROOT),*[str(ROOT/n) for n in ('tests/test_dungeon_hitboxes.c','game/coop.c','game/dungeon_combat.c','game/render.c','storage/assets.c','storage/music.c')],'-o',str(hit_exe)],check=True)
    subprocess.run([str(hit_exe),str(hit_path)],check=True)
    flags=json.loads((BUILD/'build_flags.json').read_text())+['-DGAW_DUNGEON_COMBAT=1']
    for name in ('network/network.c','game/coop.c'):
        subprocess.run([tool('avr-gcc'),*flags,'-c',str(ROOT/name),'-o',str(path.with_name(name.split('/')[-1]+'.o'))],check=True)
    q=SmsProbe.load('lab1-cleared-164');place(q,136,40);run(q,1,45);run(q,0,100);assert (q.mem[0xc0b9],q.mem[0xc040])==(148,2)
    bridge=[]
    for name in ('lab1-room-181','lab1-cleared-181'):
        q=SmsProbe.load(name);place(q,136,88);run(q,2,30);run(q,0,4);bridge.append(q.mem[0xc311]);assert q.mem[0xc0b9]==181
    assert bridge==[96,136],bridge
    result=dict(passed=True,enemy_kinds=[67,71,95],guard_hp=6,appearance_fields=ages,segment_fields=32,velocities=velocities,native_motion_fields=248,bizarrian_choice_cases=400,bat_collision_cases=32805,key_rooms=[147,197,229],killable_type95=True,cleared_gate_route=[164,148],bridge_south_before_after=bridge)
    (BUILD/'dungeons/lab1/combat-source.json').write_text(json.dumps(result,indent=2)+'\n')
    print('PASS source type-67 appearance/motion; type-95 is killable; three real key rewards and type-95 room-clear door')
    return result

if __name__=='__main__':check()
