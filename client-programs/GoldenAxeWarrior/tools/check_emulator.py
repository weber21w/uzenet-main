"""Check native gameplay in a private CUzeBox instance."""
import argparse
import json
import os
from pathlib import Path
import re
import socket
import subprocess
import time
from build import BUILD

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    private_emulator=BUILD/'network-test/emulator/cuzebox.exe'
    parser.add_argument("--emulator",type=Path,default=private_emulator)
    parser.add_argument("--port",type=int,default=28741)
    parser.add_argument("--village-only",action="store_true",help="Run only the village and checkpoint checks")
    args=parser.parse_args()
    if not args.emulator.is_file() or args.emulator.name.lower()!='cuzebox.exe':
        raise SystemExit('This regression requires the private BL5/SPI emulator; run tools/build_network_test.py first')
    directory=BUILD/"emulator"
    directory.mkdir(parents=True,exist_ok=True)
    (directory/"config.cfg").write_text(
        f"Version=1\nApiServer=1\nApiServerPort={args.port}\nFrameRateLimiter=0\nDisplayFullscreen=0\nResidentBootloader=0\nSpiRamPagesMode=3\n",encoding="ascii")
    addresses={n.split('.lto_priv.')[0]:v for n,v in json.loads((BUILD/'symbols.json').read_text()).items()}
    layout=json.loads((BUILD/"game_layout.json").read_text())
    with (directory/"emulator.log").open("w") as log:
        environment=dict(os.environ,SDL_AUDIODRIVER="dummy",SDL_VIDEODRIVER="dummy",SDL_RENDER_DRIVER="software")
        from bl5_fixture import prepare
        prepare(directory)
        command=[str(args.emulator),'services.hex']
        environment['PATH']='C:/mingw32/bin;'+environment.get('PATH','')
        process=subprocess.Popen(command,cwd=directory,
                                 creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0,
                                 env=environment,stdout=log,stderr=subprocess.STDOUT)
        try:
            deadline=time.monotonic()+20
            while True:
                try:
                    sock=socket.create_connection(("127.0.0.1",args.port),timeout=5)
                    break
                except OSError:
                    if process.poll() is not None or time.monotonic()>deadline:
                        raise RuntimeError(f"Emulator did not start; see {directory / 'emulator.log'}")
                    time.sleep(.1)
            with sock:
                stream=sock.makefile("rwb"); stream.readline()
                def cmd(command):
                    if command.startswith('SCREENSHOT '):
                        from PIL import Image
                        from io import BytesIO
                        info=cmd('SCREENSHOT_CAPTURE');data=bytearray()
                        while len(data)<info['size']:data.extend(cmd(f'SCREENSHOT_READ {len(data)} 4096')['values'])
                        Image.open(BytesIO(data)).save(command[11:]);cmd('SCREENSHOT_CLEAR')
                        return {'ok':1}
                    if command=='RESET':
                        cmd('LOAD_ROM WAIT services.hex')
                        result=cmd('WRITE_MEM SPIRAM 131068 71 70 16 239')
                        for _ in range(40):
                            frames(60)
                            if read('music_status')==[0] and read('music_command')==[0x81]:break
                        else:raise AssertionError(('BL5 reset startup',read('music_status')))
                        return result
                    stream.write((command+"\n").encode());stream.flush()
                    result=json.loads(stream.readline())
                    assert result.get("ok"),result
                    return result
                def read(name,n=1):
                    return cmd(f"READ_MEM SRAM {addresses[name]} {n}")["values"]
                def field(name):
                    return cmd(f"READ_MEM SRAM {addresses['game']+layout[name]} 1")["values"][0]
                def frames(count):
                    cmd(f"RUN_FRAMES {count}")
                    stop=time.monotonic()+30
                    while time.monotonic()<stop:
                        state=cmd("GET_STATE")
                        if state["paused"] and not state["run_frames_remaining"]: return
                        time.sleep(.005)
                    raise RuntimeError("Frame step timeout")
                cmd("PAUSE")
                cmd('LOAD_ROM WAIT services.hex')
                cmd('WRITE_MEM SPIRAM 131068 71 70 16 239')
                # This private instance's EEPROM is a disposable test fixture.
                # Invalidate its header before boot, so prior test saves do not load.
                cmd("WRITE_MEM EEPROM 0 0 0");frames(180)
                for _ in range(40):
                    if read('music_command')==[0x81]:break
                    frames(60)
                else:raise AssertionError('BL5 startup failed')
                assert read('music_status')==[0],('BL5 music load',read('music_status'),cmd('SD_STATUS'))
                initial=read("game",layout["size"])
                assert initial[layout["room"]]==3 and initial[layout["health"]]==24,(initial,cmd("GET_STATE"),addresses['game'])
                def move(mask,count):
                    # Direct room fixtures also need their first render before
                    # a one-field action (for example talking to the shopkeeper).
                    for _ in range(60):
                        if field('title') or (read('asset_status')==[0] and read('room_ready')==[field('room')]):break
                        frames(2)
                    else:raise AssertionError(('Room fixture did not load',field('room'),read('asset_status')))
                    cmd(f"SET_INPUT 0 {mask} {count}");frames(count)
                    cmd("CLEAR_INPUT 0");frames(2)
                    # A menu confirmation or transition may still be inside
                    # a BL5 transfer. Let it finish before the next timed input.
                    for _ in range(60):
                        if field('title') or (read('asset_status')==[0] and read('room_ready')==[field('room')]):break
                        frames(2)
                    else:raise AssertionError(('Room load after input',field('room'),read('asset_status')))
                    frames(2)
                assert field('title')==1 and not field('has_save')
                tick=field('tick');frames(20);assert field('tick')==tick,'Title ran gameplay'
                cmd('SCREENSHOT '+str(directory/'title.png'))
                move(256,1);assert field('title')==2 and field('menu')==1,('title confirm',field('title'),field('menu'))
                move(256,1);assert not field('title') and not field('attack'),'Title confirmation leaked into attack'
                frames(60)
                assert read('asset_status')==[0],('Initial asset load',read('asset_status'),read('bundle_open'),read('sprites_ready'),cmd('SD_STATUS'))
                if not args.village_only:
                    move(64,60);move(16,20);move(64,90)
                    assert field("room")==2,"Village exit failed"
                    move(32,20);move(64,150)
                    assert field("room")==1,"Field exit failed"
                    tick=field("tick");frames(60)
                    ticks=(field("tick")-tick)&255
                    print(f"Gameplay updates per 60 emulator frames: {ticks}")
                    assert 58<=ticks<=62,"Gameplay did not keep video cadence"
                    cmd("SET_INPUT 0 256 1");frames(1);cmd("CLEAR_INPUT 0");frames(5)
                    assert field("attack")>0,"A did not trigger an attack"
                    frames(25)
                    cmd("SCREENSHOT "+str(directory/"gameplay.png"))
                    move(8,1)
                    assert field("paused")==1,("Pause failed",read("game",layout["size"]))
                    position=read("game",4)
                    move(128,60)
                    assert read("game",4)==position,"Moved while paused"
                    assert read("sms_out_of_range")==[0]
                    # Controlled combat fixture in this private AVR instance.
                    # Offsets come from the AVR compiler, not the host ABI.
                    fixture=bytearray(layout["size"])
                    fixture[0:4]=bytes([136,0,112,0])
                    fixture[4:14]=bytes([184,0,112,0,32,6,2,0,16,0])
                    fixture[layout["room"]]=3;fixture[layout["direction"]]=1;fixture[layout["health"]]=24
                    fixture[layout["room_changed"]]=1;fixture[layout["random"]]=93;fixture[layout["enemy_state"]]=2
                    cmd(f"WRITE_MEM SRAM {addresses['game']} "+' '.join(map(str,fixture)))
                    frames(30)
                    assert read('game',layout['size'])[layout['projectiles']+layout['projectile_life']]>0,'Enemy failed to create a live projectile'
                    cmd("SCREENSHOT "+str(directory/"projectile.png"))
                    frames(25)
                    assert field('health')==20,'Projectile did not deal four damage'
                    assert read('game',2)==[128,0],'Projectile did not knock the player back'
                    fixture[layout['direction']]=3
                    cmd(f"WRITE_MEM SRAM {addresses['game']} "+' '.join(map(str,fixture)))
                    for _ in range(30):
                        frames(2)
                        if read('game',layout['size'])[layout['projectiles']+layout['projectile_reflected']]:break
                    else:raise AssertionError('Facing the projectile did not deflect it')
                    assert field('health')==24 and read('game',4)==[136,0,112,0]
                    cmd("SCREENSHOT "+str(directory/'shield.png'))
                    fixture=bytearray(layout['size'])
                    fixture[0:4]=bytes([64,0,24,0])
                    for key,value in [('room',1),('health',24),('invincible',255),('room_changed',1),('random',93),('visited',15)]:
                        fixture[layout[key]]=value
                    cmd(f"WRITE_MEM SRAM {addresses['game']} "+' '.join(map(str,fixture)))
                    move(16,120)
                    assert field('room')==5,('Northern route failed',field('room'))
                    assert field('visited')&48==48
                    cmd("SCREENSHOT "+str(directory/"north.png"))
                    move(4,1);assert field('map_open')==1
                    position=read('game',4);move(16,30);assert read('game',4)==position
                    cmd("SCREENSHOT "+str(directory/"world-map.png"))
                    move(4,1);assert not field('map_open')
                    move(32,130);assert field('room')==1,('South return failed',field('room'))
                fixture=bytearray(layout['size'])
                fixture[0:4]=bytes([136,0,80,0])
                for key,value in [('room',2),('health',5),('coins',47),('room_changed',1),('visited',63),('random',93)]:
                    fixture[layout[key]]=value
                cmd(f"WRITE_MEM SRAM {addresses['game']} "+' '.join(map(str,fixture)))
                frames(20) # Settle the injected room's SD load before timed input.
                move(16,10);assert field('room')==6,('Service building entrance failed',read('game',layout['size']),read('asset_status'))
                cmd('SCREENSHOT '+str(directory/'services.png'))
                move(32,5);assert field('room')==2,'Service building exit failed'
                move(16,10);assert field('room')==6
                # Reach the inn through the actual room collision map.
                move(16,25);move(128,50);move(16,15)
                move(256,1);assert field('dialog')==7,('Inn approach failed',read('game',4),field('dialog'))
                position=read('game',4);move(64,20);assert read('game',4)==position
                move(256,1);assert field('health')==24 and field('coins')==47 and field('dialog')==8
                cmd('SCREENSHOT '+str(directory/'inn.png'))
                # Priest confirmation on unformatted EEPROM fails visibly.
                fixture[0:4]=bytes([136,0,72,0]);fixture[layout['room']]=6
                fixture[layout['health']]=19;fixture[layout['defeated']]=21
                fixture[layout['keys']]=2;fixture[layout['feather']]=1;fixture[layout['oil']]=1
                cmd('WRITE_MEM EEPROM 0 0 0')
                cmd(f"WRITE_MEM SRAM {addresses['game']} "+' '.join(map(str,fixture)))
                move(256,1);assert field('dialog')==9
                move(256,1);frames(12);assert field('dialog')==11,('Unformatted EEPROM must report failure',field('dialog'),field('save_requested'),cmd('READ_MEM EEPROM 0 2'))
                # Format only the private emulator image; reserve another game's block.
                eeprom=bytearray([255]*2048)
                eeprom[:32]=bytes([0x5a,0x55,1,32,1,1]+[0]*26)
                marker=bytes([0x34,0x12]+list(range(30)));eeprom[32:64]=marker
                def write_eeprom(data):
                    for offset in range(0,2048,128):
                        cmd(f'WRITE_MEM EEPROM {offset} '+' '.join(map(str,data[offset:offset+128])))
                full=bytearray(eeprom)
                for block in range(2,64):full[block*32:block*32+2]=(0x2000+block).to_bytes(2,'little')
                write_eeprom(full)
                fixture[layout['visited']:layout['visited']+8]=(0x7fffffffff).to_bytes(8,'little')
                fixture[layout['defeated']+29]=4 # Room 33, slot 3.
                fixture[layout['defeated']+36]=4 # Room 41, slot 3: final checkpoint flag 160.
                cmd(f"WRITE_MEM SRAM {addresses['game']} "+' '.join(map(str,fixture)))
                move(256,1);move(256,1);frames(12);assert field('dialog')==11,'Full EEPROM must report failure'
                assert bytes(cmd('READ_MEM EEPROM 32 32')['values'])==marker
                write_eeprom(eeprom)
                cmd(f"WRITE_MEM SRAM {addresses['game']} "+' '.join(map(str,fixture)))
                move(256,1);move(256,1)
                for _ in range(24):
                    frames(5)
                    if field('dialog')!=9:break
                assert field('dialog')==10,('Priest save failed',field('dialog'),field('save_requested'),cmd('READ_MEM EEPROM 64 32'))
                assert bytes(cmd('READ_MEM EEPROM 32 32')['values'])==marker,'Save overwrote another game'
                saved=bytes(cmd('READ_MEM EEPROM 64 32')['values'])
                assert saved[:3]==bytes([0x41,0x47,21]),saved
                second=bytes(cmd('READ_MEM EEPROM 96 32')['values'])
                assert second[:2]==bytes([0x42,0x47]),second
                fonts=[int(n) for n in re.search(r'font_tiles\[\].*?=\{([^}]+)',(BUILD/'game_assets.h').read_text())[1].split(',')]
                for _ in range(10):
                    frames(2)
                    if cmd(f"READ_MEM SRAM {addresses['vram']+14*32+2} 1")['values'][0]==fonts[ord('P')-32]+30:break
                else:raise AssertionError('Save succeeded but its confirmation did not render')
                frames(2)
                cmd('SCREENSHOT '+str(directory/'saved.png'))
                cmd('RESET');frames(180)
                assert field('room')==2 and field('health')==19 and field('coins')==47
                assert field('defeated')==21 and read('game',4)==[136,0,80,0]
                assert field('keys')==2 and field('feather')==1 and field('oil')==1
                assert read('game',layout['size'])[layout['visited']:layout['visited']+4]==[255,255,255,255]
                assert read('game',layout['size'])[layout['defeated']+29]==4
                assert read('game',layout['size'])[layout['visited']+4]==127
                assert read('game',layout['size'])[layout['defeated']+36]==4
                # A torn/corrupt save must not change the fresh-game state.
                cmd(f'WRITE_MEM EEPROM 70 {saved[6]^1}')
                cmd('RESET');frames(180)
                assert field('room')==3 and field('health')==24
                cmd(f'WRITE_MEM EEPROM 70 {saved[6]}')
                cmd('RESET');frames(180);assert field('room')==2
                # Missing or torn second halves must reject the entire save.
                cmd(f'WRITE_MEM EEPROM 100 {second[4]^1}')
                cmd('RESET');frames(180);assert field('room')==3
                cmd(f'WRITE_MEM EEPROM 100 {second[4]}')
                cmd('WRITE_MEM EEPROM 96 0 0')
                cmd('RESET');frames(180);assert field('room')==3
                cmd('WRITE_MEM EEPROM 96 66 71')
                cmd('RESET');frames(180);assert field('room')==2
                move(256,1);assert field('title')==2 and field('menu')==0,('Continue menu',field('title'),field('menu'),read('music_status'),read('bundle_open'))
                move(256,1);assert not field('title')
                cmd(f"WRITE_MEM SRAM {addresses['game']+layout['health']} 0")
                frames(2);move(8,1);assert field('health')==19 and field('coins')==47
                move(8,1);assert field('paused')
                move(4,1);assert field('dialog')==23
                move(8,1);assert not field('dialog') and field('paused'),'New game cancel failed'
                move(4,1);move(256,1)
                assert field('title')==1 and field('room')==2,'Return to title failed'
                move(256,1);move(32,1);move(256,1)
                assert not field('title') and field('room')==3 and field('health')==24,'New game menu failed'
                cmd('RESET');frames(180);assert field('room')==2,'New game erased the saved checkpoint'
                # Enter Continue normally so the new application initializes
                # its sprite bank before injecting the shop room fixture.
                move(256,1);move(256,1);assert not field('title')
                # Shop -> inventory -> outdoor feather use, through actual pad edges.
                fixture=bytearray(layout['size']);fixture[0:4]=bytes([40,0,88,0])
                for key,value in [('room',6),('health',13),('coins',255),('room_changed',1),('checkpoint',1)]:
                    fixture[layout[key]]=value
                cmd(f"WRITE_MEM SRAM {addresses['game']} "+' '.join(map(str,fixture)))
                move(256,1);assert field('dialog')==12
                frames(4);cmd('SCREENSHOT '+str(directory/'shop.png'))
                move(256,1);assert field('keys')==1 and field('coins')==195
                move(256,1);move(32,3);move(256,1)
                assert field('feather')==1 and field('coins')==135
                move(256,1);move(32,3);move(256,1)
                assert field('oil')==1 and field('coins')==5
                move(256,1);move(256,1);assert field('dialog')==16 and field('coins')==5
                move(1,1);assert not field('dialog'),'B close was lost'
                move(1,1);assert field('dialog')==14,'B inventory was lost'
                move(32,3);assert field('menu')==1
                frames(4);cmd('SCREENSHOT '+str(directory/'inventory.png'))
                move(256,1);assert field('dialog')==22 and field('feather')==1
                move(1,1)
                fixture=bytearray(read('game',layout['size']))
                fixture[0:4]=bytes([136,0,112,0]);fixture[layout['room']]=1;fixture[layout['room_changed']]=1
                cmd(f"WRITE_MEM SRAM {addresses['game']} "+' '.join(map(str,fixture)))
                move(1,1);move(32,3);move(256,1);assert field('dialog')==18
                move(8,1);assert field('feather')==1 and field('room')==1
                move(1,1);move(32,3);move(256,1);move(256,1)
                assert field('room')==2 and field('feather')==0 and field('health')==13 and field('coins')==5
                frames(30);position=read('game',4);move(128,5)
                assert read('game',4)!=position,'Closing inventory left gameplay frozen'
                # Traverse both newly extracted outdoor routes on AVR.
                for room,x,y,mask,target,name in [(0,24,24,64,8,'west-road'),(4,240,24,128,9,'east-bridge'),(5,24,24,64,10,'west-north'),(5,112,24,16,11,'north-woods'),(5,240,24,128,12,'north-east'),(10,24,24,64,13,'north-west-road'),(13,24,64,64,14,'west-lanes'),(14,224,24,16,15,'graveyard'),(15,240,96,128,16,'graveyard-east'),(9,240,104,128,17,'east-river'),(17,240,104,128,18,'river-grove'),(18,24,104,64,17,'river-grove-return'),(18,240,104,128,19,'sea-coast'),(19,24,104,64,18,'sea-coast-return'),(8,24,24,64,20,'western-clearing'),(20,240,24,128,8,'western-clearing-return'),(20,112,152,32,21,'southern-glade'),(21,112,24,16,20,'southern-glade-return'),(14,48,152,32,22,'western-junction'),(22,48,24,16,14,'junction-north'),(22,32,152,32,20,'junction-south'),(20,32,24,16,22,'junction-return'),(21,240,24,128,23,'river-bend'),(23,24,24,64,21,'river-bend-west'),(23,184,24,16,8,'river-bend-north'),(8,184,152,32,23,'river-bend-south'),(21,32,152,32,24,'ocean-shore'),(24,32,24,16,21,'ocean-shore-return'),(16,40,24,16,25,'statue-forest'),(25,40,152,32,16,'statue-forest-return'),(25,240,56,128,26,'forest-clearing'),(26,24,56,64,25,'clearing-return'),(26,240,56,128,27,'eastern-forest'),(27,24,56,64,26,'eastern-return'),(27,152,152,32,11,'upper-north-woods'),(11,152,24,16,27,'upper-woods-return'),(11,24,64,64,28,'temple-approach'),(28,240,64,128,11,'temple-return'),(11,240,56,128,29,'snake-grove'),(29,24,56,64,11,'grove-west-return'),(2,112,152,32,30,'southern-field'),(30,112,24,16,2,'village-north-return'),(24,240,40,128,31,'eastern-shore'),(31,24,40,64,24,'shore-west-return'),(17,80,24,16,32,'rocky-pass'),(32,80,152,32,17,'rocky-pass-return'),(32,112,24,16,33,'northern-grove'),(33,112,152,32,32,'northern-grove-return'),(30,112,152,32,34,'southern-meadow'),(34,112,24,16,30,'southern-meadow-return'),(33,112,24,16,35,'mountain-foot'),(35,112,152,32,33,'mountain-foot-return'),(34,240,56,128,36,'southern-road'),(36,24,56,64,34,'southern-road-return'),(36,240,56,128,38,'southern-crossroads'),(38,24,56,64,36,'crossroads-return'),(36,112,152,32,39,'southern-lowlands'),(39,112,24,16,36,'lowlands-return'),(38,112,152,32,40,'southern-copse'),(40,112,24,16,38,'copse-return'),(38,240,56,128,41,'eastern-road'),(41,24,56,64,38,'eastern-road-return')]:
                    fixture=bytearray(layout['size']);fixture[:4]=bytes([x,0,y,0])
                    for key,value in [('room',room),('health',24),('invincible',255),('room_changed',1)]:fixture[layout[key]]=value
                    cmd(f"WRITE_MEM SRAM {addresses['game']} "+' '.join(map(str,fixture)))
                    move(mask,45);assert field('room')==target,(name,field('room'))
                    high=cmd(f"READ_MEM SRAM {addresses['game']+layout['visited']+(target-3 if target>37 else target-2 if target>=34 else target-26 if target>=32 else target)//8} 1")['values'][0]
                    assert high&(1<<((target-3 if target>37 else target-2 if target>=34 else target-26 if target>=32 else target)%8)),(name,'visited bit')
                    if target in (8,16,20):
                        actors=cmd(f"READ_MEM SRAM {addresses['game']+layout['enemies']} 70")['values']
                        expected={8:[38,38,38,39,39,39,0],16:[43,43,43,41,41,41,0],20:[33,33,33,33,39,39,39]}[target]
                        assert actors[4::10]==expected,(name,'complete encounter',actors[4::10])
                    frames(2);cmd('SCREENSHOT '+str(directory/(name+'.png')))
                # Actual fatal contact exercises main-loop redraw/music gates.
                fixture=bytearray(layout['size']);fixture[:4]=bytes([112,0,152,0])
                for key,value in [('room',35),('health',24),('invincible',255),('room_changed',1)]:fixture[layout[key]]=value
                cmd(f"WRITE_MEM SRAM {addresses['game']} "+' '.join(map(str,fixture)))
                frames(20);move(16,60);assert field('room')==37,'Northern house route failed'
                cmd('SCREENSHOT '+str(directory/'north-house.png'));assert read('music_command')==[0x87]
                fixture=bytearray(read('game',layout['size']));fixture[:4]=bytes([216,0,72,0])
                for key,value in [('health',5),('mana',2),('coins',19),('direction',0),('steps',0),('dialog',0)]:fixture[layout[key]]=value
                cmd(f"WRITE_MEM SRAM {addresses['game']} "+' '.join(map(str,fixture)))
                move(256,1);move(256,1)
                assert field('health')==5 and field('coins')==19 and field('mana')==2,'Poor inn changed stats'
                move(1,1);cmd(f"WRITE_MEM SRAM {addresses['game']+layout['coins']} 20")
                move(256,1);move(256,1)
                assert field('health')==24 and field('coins')==0 and field('mana')==2,'Paid inn failed'
                move(1,1)
                fixture=bytearray(read('game',layout['size']));fixture[:4]=bytes([152,0,72,0])
                for key,value in [('health',5),('mana',2),('coins',200),('direction',0),('steps',0),('apple',0)]:fixture[layout[key]]=value
                cmd(f"WRITE_MEM SRAM {addresses['game']} "+' '.join(map(str,fixture)))
                move(256,1);move(256,1);assert field('apple')==1 and field('coins')==100
                move(1,1);move(1,1);move(16,1);move(256,1);move(256,1)
                assert field('health')==24 and field('mana')==2 and field('apple')==0,'Golden apple effect failed'
                fixture=bytearray(read('game',layout['size']));fixture[:4]=bytes([184,0,72,0])
                for key,value in [('health',19),('coins',47),('apple',1),('direction',0),('steps',0),('dialog',0)]:fixture[layout[key]]=value
                cmd(f"WRITE_MEM SRAM {addresses['game']} "+' '.join(map(str,fixture)))
                move(256,1);move(256,1);frames(120);assert field('dialog')==10
                cmd('RESET');frames(180)
                assert field('room')==35 and field('checkpoint')==2 and field('apple')==1
                assert read('game',4)==[104,0,80,0],'Northern checkpoint anchor failed'
                move(256,1);move(256,1)
                fixture=bytearray(layout['size']);fixture[0:4]=bytes([128,0,112,0])
                for key,value in [('room',3),('health',2),('room_changed',1)]:fixture[layout[key]]=value
                e=layout['enemies'];fixture[e:e+10]=bytes([128,0,112,0,38,2,0,0,32,100])
                fixture[layout['enemy_state']]=1
                cmd(f"WRITE_MEM SRAM {addresses['game']} "+' '.join(map(str,fixture)))
                for _ in range(30):
                    frames(1)
                    if field('death_timer'):break
                else:raise AssertionError('Fatal contact did not start defeat presentation')
                assert not field('health') and read('music_command')==[0x84]
                position=read('game',4);timer=field('death_timer')
                cmd('SET_INPUT 0 8 120');frames(30)
                assert not field('health') and field('death_timer')<timer and read('game',4)==position
                assert read('music_command')==[0x84]
                cmd('SCREENSHOT '+str(directory/'player-defeat.png'))
                frames(75)
                assert not field('health') and not field('death_timer') and read('music_command')==[0x8a]
                cmd('SCREENSHOT '+str(directory/'player-game-over.png'))
                cmd('CLEAR_INPUT 0');frames(2);move(8,1)
                assert field('health')==19 and field('coins')==47 and not field('death_timer')
                print('PASS AVR fatal contact, delayed Game Over redraw/music, held-Start lock and fresh checkpoint retry')
                cmd("QUIT")
                print("PASS emulator: village, inventory purchases/save/reload, B edges, feather travel, corruption rejection, new game")
        finally:
            if process.poll() is None:
                process.terminate()
            process.wait(timeout=5)

if __name__=="__main__": main()
