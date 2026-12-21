"""Two private AVR instances using timed UART/PA7 and real UzeNet endpoints.

No public server, provisioned module or user emulator is touched. The fixture
replaces Room sockets and adds loss, delay and duplicates; firmware packet
framing, authentication, reliable OOB and AVR game code execute normally.
"""
import ctypes as C
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import time
from build import ROOT,BUILD
from bl5_fixture import prepare

OUT=BUILD/'network-test'

class Api:
    def __init__(self,port):
        self.sock=socket.create_connection(('127.0.0.1',port),timeout=5)
        self.stream=self.sock.makefile('rwb');self.stream.readline()
    def command(self,text):
        self.stream.write((text+'\n').encode());self.stream.flush()
        result=json.loads(self.stream.readline());assert result.get('ok'),(text,result)
        return result
    def frames(self,n):
        self.command(f'RUN_FRAMES {n}');end=time.monotonic()+30
        while time.monotonic()<end:
            state=self.command('GET_STATE')
            if state['paused'] and not state['run_frames_remaining']:return
            time.sleep(.001)
        raise TimeoutError('frame step')
    def memory(self,address,n):
        return bytes(self.command(f'READ_MEM SRAM {address} {n}')['values'])
    def close(self):self.stream.close();self.sock.close()

def main():
    global OUT
    import argparse
    parser=argparse.ArgumentParser(description=__doc__)
    options=parser.add_mutually_exclusive_group()
    options.add_argument('--encounters-only',action='store_true',help='Join normally, then exercise the seven-actor clearing and later forest/temple battles')
    options.add_argument('--extensions-only',action='store_true',help='Join normally, then test the new snake grove, village field and eastern shore')
    options.add_argument('--rocky-pass-only',action='store_true',help='Join normally, then test the new rocky pass, map fact and trusted type-35 hit')
    options.add_argument('--northern-grove-only',action='store_true',help='Join normally, then test the northern grove, skeleton rest-window hit and reclaimed map fact')
    options.add_argument('--mountain-road-only',action='store_true',help='Check mountain approach, southern road, upper exploration and SPI spawn metadata')
    options.add_argument('--southern-extensions-only',action='store_true',help='Check source rooms 182/197/198/183, high exploration bits and trusted kills across handoffs')
    options.add_argument('--house-only',action='store_true',help='Check northern house travel and personal apple dialogue/use over a live UART connection')
    args=parser.parse_args()
    if args.encounters_only:OUT=BUILD/'network-encounters-test'
    if args.extensions_only:OUT=BUILD/'network-extensions-test'
    if args.rocky_pass_only:OUT=BUILD/'network-rocky-pass-test'
    if args.northern_grove_only:OUT=BUILD/'network-northern-grove-test'
    if args.mountain_road_only:OUT=BUILD/'network-mountain-road-test'
    if args.southern_extensions_only:OUT=BUILD/'network-southern-extensions-test'
    if args.house_only:OUT=BUILD/'network-house-test'
    from extract_game import ROOMS
    from ast import literal_eval
    from re import search
    body=search(r'burn_index\[\]\[160\].*?=(\{.*?\});',(BUILD/'game_assets.h').read_text())[1]
    burn_rows=literal_eval(body.replace('{','[').replace('}',']'))
    assert len(burn_rows)==3 and all(len(row)==160 for row in burn_rows)
    indices=burn_rows[0]
    OUT.mkdir(parents=True,exist_ok=True)
    emulator=BUILD/'network-test/emulator/cuzebox.exe'
    if not emulator.exists() or not (BUILD/'network-test/peer.dll').exists():
        raise SystemExit('Run tools/build_network_test.py first')
    symbols=json.loads((BUILD/'symbols.json').read_text());layout=json.loads((BUILD/'game_layout.json').read_text())
    def sym(n):
        return symbols[n] if n in symbols else next(v for k,v in symbols.items() if k.startswith(n+'.lto_priv.'))
    dll_path=os.add_dll_directory('C:/mingw32/bin') if os.name=='nt' else None
    lib=C.CDLL(str(BUILD/'network-test/peer.dll'));lib.fixture_reset()
    apis=[];procs=[];logs=[];report={'passed':False};steps=[0,0];at=[bytearray(),bytearray()];replies=[[],[]];ack=[0,0];entered=[False,False]
    active=[True,True];field=0;clock=0;lost=False
    commands=[b'+++',b'AT\r\n',b'AT+UART_CUR=57600,8,1,0,0\r\n',b'AT\r\n',b'AT+CIPSEND\r\n']
    def read(i,n,k=1):return int.from_bytes(apis[i].memory(sym(n),k),'little')
    def gf(i,n,k=1):return int.from_bytes(apis[i].memory(sym('game')+layout[n],k),'little')
    def write(i,n,v,offset=0):apis[i].command(f'WRITE_MEM SRAM {sym(n)+offset} '+' '.join(map(str,v)))
    def gw(i,n,v):write(i,'game',v,layout[n])
    def record(kind,payload):
        data=bytes([kind])+bytes(payload);crc=0
        for b in data:
            crc^=b
            for _ in range(8):crc=((crc<<1)^(7 if crc&128 else 0))&255
        return bytes([126])+b''.join(bytes([125,b^32]) if b in (125,126) else bytes([b]) for b in data+bytes([crc]))+bytes([126])
    def probe(i,args=''):
        p=apis[i].command('NET_PROBE '+args);assert not p['overrun'],(i,p)
        for b in p['tx']:
            if steps[i]<5:
                at[i].append(b);expected=commands[steps[i]];assert expected.startswith(at[i]),(i,steps[i],bytes(at[i]))
                if bytes(at[i])==expected:
                    if steps[i] in (1,3):replies[i]+=list(b'\r\nOK\r\n')
                    elif steps[i]==4:replies[i]+=list(b'\r\nOK\r\n>')
                    steps[i]+=1;at[i].clear()
            else:lib.fixture_byte(i,b,clock)
        return p
    def pump(n=1):
        nonlocal field,clock,lost
        for _ in range(n):
            field+=1;clock+=17
            for i,a in enumerate(apis):
                a.frames(1)
                if active[i]:
                    probe(i)
                    if replies[i]:data=replies[i];replies[i]=[];probe(i,'RX '+' '.join(map(str,data)))
                    phase=a.memory(sym('net_serial')+34,1)[0]
                    if phase==3 and not ack[i]:probe(i,'ACK 1');ack[i]=field+3
                    if ack[i] and field>=ack[i] and not entered[i]:
                        probe(i,'ACK 0');probe(i,'RX '+' '.join(map(str,record(128,[85,78,4,2,255,1,0,7,6,40]))));entered[i]=True
                    assert read(i,'net_phase') not in (0,8),(field,i,'network stopped',steps,phase,read(i,'net_error'),list(a.memory(sym('net_serial'),28)))
                assert not read(i,'sms_out_of_range'),(field,i,'audio state')
            lib.fixture_poll(clock)
            for i in range(2):
                if not active[i]:continue
                data=[]
                while (b:=lib.fixture_take(i))>=0:data.append(b)
                if data:
                    if not lost and lib.fixture_records()>20:lost=True
                    else:probe(i,'RX '+' '.join(map(str,data)))
    def until(predicate,budget,label):
        for _ in range(budget):
            pump()
            if predicate():return
        raise AssertionError((label,field,[{'phase':read(i,'net_phase'),'mode':gf(i,'net_mode'),'coop':list(apis[i].memory(sym('coop'),layout['coop_size']))} for i in range(2)]))
    try:
        for i in range(2):
            folder=OUT/str(i);folder.mkdir(exist_ok=True);shutil.copy2(ROOT/'default/GAW.UZE',folder/'GAW.UZE')
            prepare(folder)
            with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
            (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nRenderPath=3\nFrameMerge=0\nResidentBootloader=0\nSpiRamPagesMode=3\n')
            log=(folder/'emulator.log').open('w');logs.append(log)
            startup=None
            if os.name=='nt':
                startup=None
            proc=subprocess.Popen([str(emulator),'GAW.UZE'],cwd=folder,stdout=log,stderr=log,startupinfo=startup,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0,
                env={**os.environ,'PATH':'C:/mingw32/bin;'+os.environ.get('PATH',''),'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'})
            procs.append(proc)
            for _ in range(150):
                try:api=Api(port);break
                except OSError:
                    assert proc.poll() is None,('startup',i,proc.returncode,(folder/'emulator.log').read_text(errors='replace')[-1500:]);time.sleep(.1)
            else:raise RuntimeError('emulator startup')
            apis.append(api);api.command('LOAD_ROM WAIT services.hex')
            api.command('WRITE_MEM EEPROM 0 0 0') # Private test consoles start without an earlier retry checkpoint.
            api.command('WRITE_MEM SPIRAM 131068 71 70 16 239') # Native-menu regression fixture.
            for _ in range(40):
                api.frames(60)
                if read(i,'music_command')==0x81:break
            else:raise AssertionError('Music startup did not finish')
            assert read(i,'music_status')==0,'BL5/SPI music not ready'
            report['spi_music_playing']=True
            assert gf(i,'room')==3
            assert gf(i,'title')==1
            probe(i,'ON')
            for mask in [32,256,256]:
                api.command(f'SET_INPUT 0 {mask} 2');api.frames(4)
            assert not gf(i,'title') and gf(i,'title_mode')==0
            # Starting clears frontend fields; the title choice enabled UART.
            gw(i,'invincible',[255]);write(i,'game',[40+i*100,0,128,0])
            api.command('STACK_PROBE CLEAR')
        until(lambda:all(read(i,'net_phase')==6 and apis[i].memory(sym('coop')+layout['coop_ready'],1)[0] for i in range(2)),600,'join')
        until(lambda:gf(0,'net_mode')==1 and gf(1,'net_mode')==2 and apis[1].memory(sym('coop')+layout['coop_have_state'],1)[0],600,'initial snapshot')
        report['joined_at']=field;print('Joined at field',field,flush=True)
        for api in apis:
            for slot_at,value in ((129312,60),):
                api.command(f'WRITE_MEM SPIRAM {slot_at} '+' '.join([str(value)]*3))

        seed=next(n for n in range(256) if (n*109+89)&255==224)
        report['scope']='house' if args.house_only else 'southern-extensions' if args.southern_extensions_only else 'mountain-road' if args.mountain_road_only else 'northern-grove' if args.northern_grove_only else 'rocky-pass' if args.rocky_pass_only else 'extensions' if args.extensions_only else 'encounters' if args.encounters_only else 'complete'
        if not args.encounters_only and not args.extensions_only and not args.rocky_pass_only and not args.northern_grove_only and not args.mountain_road_only and not args.southern_extensions_only and not args.house_only:
            # Use actual native enemies, retaining timers/state in the snapshot.
            for i in range(2):
                gw(i,'enemies',[0]*70);gw(i,'projectiles',[0]*32);gw(i,'invincible',[255])
            gw(0,'enemies',[100,0,80,0,32,6,0,0,255,0]);gw(0,'enemy_state',[3,0,0,0,0]);gw(0,'generation',[1]*7)
            until(lambda:apis[1].memory(sym('game')+layout['enemies']+5,1)[0]==6,400,'enemy replication')
            # Client's real axe hits the displayed enemy. Move the master's copy
            # away after local detection, before the reliable hit reaches it.
            write(1,'game',[100,0,104,0]);gw(1,'direction',[0]);apis[1].command('SET_INPUT 0 256 2')
            until(lambda:apis[1].memory(sym('coop')+layout['coop_count'],1)[0]>0,90,'client hit detection')
            gw(0,'enemies',[220,0,144,0]);
            until(lambda:apis[0].memory(sym('game')+layout['enemies']+5,1)[0]==4,400,'trusted hit')
            until(lambda:apis[1].memory(sym('game')+layout['enemies']+5,1)[0]==4 and not apis[1].memory(sym('coop')+layout['coop_count'],1)[0],400,'confirmed hit snapshot')
            assert gf(0,'health')==24;report['trusted_out_of_position_hit']=True
            report['confirmed_at']=field;print('Trusted hit confirmed at',field,flush=True)
            # Repeated OOB and packet delivery cannot apply the same swing twice.
            pump(90);assert apis[0].memory(sym('game')+layout['enemies']+5,1)[0]==4
            report['duplicate_hit_ignored']=True
            # Quest facts merge both ways; money and purchased consumables stay personal.
            gw(0,'quests',[5,0]);gw(1,'quests',[8,0]);
            visited=gf(0,'visited',4);gw(0,'visited',[visited&255,(visited>>8)&255,1,0]);gw(0,'coins',[17]);gw(1,'coins',[29])
            until(lambda:gf(0,'quests',2)==13 and gf(1,'quests',2)==13,400,'shared facts')
            assert gf(0,'coins')==17 and gf(1,'coins')==29
            until(lambda:gf(1,'visited',4)&0x10000,400,'shared high visited bits')
            report['wide_visited_facts']=True
            report['shared_facts_personal_wallets']=True
            # Authority leaves; remaining client adopts the complete accepted state.
            gw(0,'room',[2]);
            until(lambda:gf(1,'net_mode')==1 and gf(1,'peer_room')==255,400,'authority handoff')
            assert apis[1].memory(sym('game')+layout['enemies']+5,1)[0]==4
            gw(0,'room',[3]);
            until(lambda:gf(0,'net_mode')==2 and gf(1,'net_mode')==1 and gf(0,'peer_room')==3,500,'join resident seat 1')
            report['resident_authority_handoff']=True
            # Kill a real enemy from the follower, then contest its single drop.
            for i in range(2):
                gw(i,'enemies',[0]*70);gw(i,'projectiles',[0]*32);gw(i,'invincible',[255])
            gw(1,'enemies',[100,0,80,0,38,2,0,0,255,0]);gw(1,'enemy_state',[3,0,0,0,0]);gw(1,'generation',[7]*7)
            write(1,'game',[40,0,128,0]);write(0,'game',[100,0,104,0]);gw(0,'direction',[0])
            until(lambda:gf(0,'generation')==7 and apis[0].memory(sym('game')+layout['enemies']+5,1)[0]==2,400,'weak enemy replication')
            gw(1,'random',[131]) # Original drop table: next random byte 32 -> one horn.
            apis[0].command('SET_INPUT 0 256 2')
            until(lambda:apis[1].memory(sym('game')+layout['enemies']+5,1)[0]==0,400,'follower kill')
            until(lambda:apis[0].memory(sym('game')+layout['enemies']+9,1)[0]==8 and not apis[0].memory(sym('coop')+layout['coop_count'],1)[0],400,'confirmed death/drop')
            coins=[gf(i,'coins') for i in range(2)]
            write(0,'game',[100,0,80,0]);write(1,'game',[100,0,80,0])
            until(lambda:not apis[0].memory(sym('game')+layout['enemies']+9,1)[0] and not apis[0].memory(sym('coop')+layout['coop_count'],1)[0],400,'contested pickup')
            assert sum(gf(i,'coins')-coins[i] for i in range(2))==1
            report['single_contested_drop']=True
            # This time only the follower can collect; its award arrives once.
            write(1,'game',[40,0,128,0]);write(0,'game',[120,0,80,0]);coins=[gf(i,'coins') for i in range(2)]
            gw(1,'enemies',[120,0,80,0,32,0,0,0,0,9]);gw(1,'generation',[8]*7)
            until(lambda:gf(0,'coins')==coins[0]+5 and not apis[0].memory(sym('coop')+layout['coop_count'],1)[0],600,'follower pickup award')
            assert gf(1,'coins')==coins[1];pump(90);assert gf(0,'coins')==coins[0]+5
            report['follower_pickup_awarded_once']=True
            # Typed rewards must heal/refill only the collecting player, once.
            gw(0,'health',[5]);gw(0,'mana',[5]);owner_health=gf(1,'health');owner_mana=gf(1,'mana')
            for loot,generation,field_name in [(10,9,'health'),(12,10,'mana')]:
                gw(1,'enemies',[120,0,80,0,32,0,0,0,0,loot]);gw(1,'generation',[generation]*7)
                until(lambda:gf(0,field_name)==13 and not apis[0].memory(sym('coop')+layout['coop_count'],1)[0],600,'personal '+field_name+' pickup')
                pump(45);assert gf(0,field_name)==13,'Duplicate reward'
                assert gf(1,'health')==owner_health and gf(1,'mana')==owner_mana
            report['personal_health_magic_pickups']=True
            keys=[gf(i,'keys') for i in range(2)]
            gw(1,'enemies',[120,0,80,0,32,0,0,0,0,14]);gw(1,'generation',[11]*7)
            until(lambda:gf(0,'keys')==keys[0]+1 and not apis[0].memory(sym('coop')+layout['coop_count'],1)[0],600,'personal key pickup')
            pump(45);assert gf(0,'keys')==keys[0]+1 and gf(1,'keys')==keys[1]
            report['personal_key_pickup']=True
            # A follower collects a clock; its authoritative effect freezes the
            # red snake's AI on both screens, with type-23 shots still supported.
            # Leaf charge replication is checked after the clock is accepted, so
            # movement into a wall during request latency cannot invalidate it.
            gw(1,'enemies',[120,0,80,0,32,0,0,0,0,13,184,0,128,0,42,12,2,0,200,0,160,0,128,0,58,2,2,0,8,0]+[0]*40)
            gw(1,'enemy_state',[0,3,0,0,0]);gw(1,'generation',[12]*7)
            gw(1,'projectiles',[200,0,128,0,2,128,2,0]+[0]*24)
            # Observe the authority immediately: a reliable receipt can arrive
            # after a short-lived effect has already ended under injected loss.
            until(lambda:apis[1].memory(sym('game')+layout['enemies']+19,1)[0]>0,600,'authoritative freeze clock')
            decision=apis[1].memory(sym('game')+layout['enemies']+18,1)[0]
            frozen=apis[1].memory(sym('game')+layout['enemies']+19,1)[0]
            assert frozen>45,('fresh clock timer',frozen)
            # Exercise the valid frozen-charge state over real UART; native tests
            # separately cover a moving charge being frozen by game_award.
            gw(1,'enemy_state',[0,3,252,0,0])
            pump(45)
            after=apis[1].memory(sym('game')+layout['enemies']+18,2)
            assert after[0]==decision and 0<after[1]<frozen,('clock progression',decision,frozen,list(after))
            assert apis[1].memory(sym('game')+layout['enemy_state']+2,1)[0]==252
            print('Authoritative clock froze snake and leaf charge for 45 updates',flush=True)
            until(lambda:apis[0].memory(sym('game')+layout['enemy_state']+2,1)[0]==252 and
                  apis[0].memory(sym('game')+layout['enemies']+24,1)[0]==58,600,'frozen leaf charge replication')
            until(lambda:apis[0].memory(sym('game')+layout['enemies']+14,1)[0]==42 and
                  not apis[0].memory(sym('coop')+layout['coop_count'],1)[0],600,'shared clock receipt')
            assert apis[0].memory(sym('game')+layout['projectiles']+6,1)[0]==2
            assert gf(0,'mana')==13
            report['shared_snake_freeze_clock']=True
            report['shared_leaf_charge_state']=True
            gw(1,'enemies',[0]*70);gw(1,'projectiles',[0]*32)
            until(lambda:not apis[0].memory(sym('game')+layout['enemies']+15,1)[0],400,'clear snake fixture')
            # Peer axe overlaps the other player, with no enemies left to hurt us.
            health=[gf(i,'health') for i in range(2)]
            write(1,'game',[120,0,80,0]);write(0,'game',[120,0,104,0]);gw(0,'direction',[0]);apis[0].command('SET_INPUT 0 256 40')
            pump(60);assert [gf(i,'health') for i in range(2)]==health
            report['no_friendly_fire']=True
            # Drop the follower's actual session, continue solo, then join again.
            for mask in [8,4]:
                apis[0].command(f'SET_INPUT 0 {mask} 2');pump(5)
            assert gf(0,'dialog')==23
            active[0]=False;apis[0].command('SET_INPUT 0 256 2');lib.fixture_leave(0)
            until(lambda:read(0,'net_phase')==0 and gf(1,'net_mode')==1,300,'disconnect')
            pump(30);assert gf(1,'quests',2)==13
            steps[0]=ack[0]=0;entered[0]=False;at[0].clear();replies[0]=[]
            assert gf(0,'title')==1
            probe(0,'ON')
            for mask in [32,256,256]:
                apis[0].command(f'SET_INPUT 0 {mask} 2')
                if mask==256 and not gf(0,'title'):break
                # Keep the other live client serviced while navigating offline.
                pump(4)
            active[0]=True
            until(lambda:read(0,'net_phase')==6 and gf(0,'net_mode')==2 and gf(1,'net_mode')==1 and
                  apis[0].memory(sym('coop')+layout['coop_have_state'],1)[0],800,'rejoin resident')
            until(lambda:gf(0,'quests',2)==13,400,'rejoined quest facts');report['disconnect_rejoin']=True
            # Both real AVR clients traverse the new northern gate. This exercises
            # room ID 15, the highest visited bit and the graveyard tile window.
            for i in range(2):
                gw(i,'room',[14]);write(i,'game',[224,0,24,0]);gw(i,'health',[24]);gw(i,'invincible',[255])
                gw(i,'steps',[0]);gw(i,'attack',[0]);gw(i,'room_changed',[1])
                apis[i].command('SET_INPUT 0 16 45')
            pump(45)
            def graveyard_synced():
                if not all(gf(i,'room')==15 and gf(i,'peer_room')==15 and
                           apis[i].memory(sym('coop')+layout['coop_have_state'],1)[0] for i in range(2)):return False
                if {gf(i,'net_mode') for i in range(2)}!={1,2}:return False
                actors=[apis[i].memory(sym('game')+layout['enemies'],70) for i in range(2)]
                signatures=[[(a[n*10+4],a[n*10+5]) for n in range(5)] for a in actors]
                return signatures[0]==signatures[1] and signatures[0]==[(33,10)]*3+[(39,6)]*2
            until(graveyard_synced,600,'graveyard room-15 authority and matching encounter')
            pump(60)
            assert graveyard_synced()
            assert all(gf(i,'visited',2)&0x8000 for i in range(2))
            report['graveyard_room15_travel']=True
            # Enter room 16 through the real eastern gate, past the old 4-bit ID limit.
            for i in range(2):
                write(i,'game',[240,0,96,0]);gw(i,'steps',[0]);gw(i,'attack',[0]);gw(i,'health',[24]);gw(i,'invincible',[255])
                apis[i].command('SET_INPUT 0 128 45')
            pump(45)
            def east_synced():
                if not all(gf(i,'room')==16 and gf(i,'peer_room')==16 and
                           apis[i].memory(sym('coop')+layout['coop_have_state'],1)[0] for i in range(2)):return False
                if {gf(i,'net_mode') for i in range(2)}!={1,2}:return False
                actors=[apis[i].memory(sym('game')+layout['enemies'],70) for i in range(2)]
                return all([(a[n*10+4],a[n*10+5]) for n in range(7)]==[(43,14)]*3+[(41,8)]*3+[(0,0)] for a in actors)
            until(east_synced,600,'room-16 matching encounter')
            assert all(gf(i,'visited',4)&0x10000 for i in range(2))
            owner=0 if gf(0,'net_mode')==1 else 1;follower=owner^1
            # Freeze other actors so one controlled native decision produces the mark.
            actors=bytearray(apis[owner].memory(sym('game')+layout['enemies'],70))
            actors[:10]=bytes([152,0,128,0,43,14,1,0,0,0])
            for n in range(1,7):actors[n*10+9]=255 if actors[n*10+5] else actors[n*10+9]
            gw(owner,'enemies',actors);gw(owner,'enemy_state',[1,0,0,0,0]);gw(owner,'burned',[0]*14)
            seed=next(n for n in range(256) if (n*109+89)&255==224);gw(owner,'random',[seed])
            slot=indices[121];assert slot<68;byte=slot>>3;mask=1<<(slot&7)
            def marked(i):return apis[i].memory(sym('game')+layout['burned']+byte,1)[0]&mask
            until(lambda:marked(owner),120,'authoritative ground mark')
            until(lambda:marked(follower),600,'shared ground mark')
            report['room16_ground_marks']=True
            # The resident keeps the changed floor when authority leaves and rejoins.
            write(owner,'game',[24,0,96,0]);gw(owner,'steps',[0]);apis[owner].command('SET_INPUT 0 64 45');pump(45)
            until(lambda:gf(owner,'room')==15 and gf(follower,'net_mode')==1 and gf(follower,'peer_room')==255,400,'terrain authority handoff')
            assert marked(follower)
            write(owner,'game',[240,0,96,0]);gw(owner,'steps',[0]);apis[owner].command('SET_INPUT 0 128 45');pump(45)
            def reentry_synced():
                if not (gf(owner,'room')==16 and gf(owner,'net_mode')==2 and gf(follower,'net_mode')==1 and
                        read(owner,'coop',2)==read(follower,'coop',2) and
                        apis[owner].memory(sym('coop')+layout['coop_have_state'],1)[0] and marked(owner)):return False
                actors=apis[owner].memory(sym('game')+layout['enemies'],70)
                return [(actors[n*10+4],actors[n*10+5]) for n in range(7)]==[(43,14)]*3+[(41,8)]*3+[(0,0)]
            until(reentry_synced,800,'terrain reentry complete current battle')
            assert marked(follower);report['terrain_authority_handoff']=True
            pump(60)
            # Traverse the eastern bridge into the river encounter on both AVRs.
            for i in range(2):
                gw(i,'room',[9]);gw(i,'burned',[0]*14)
                write(i,'game',[240,0,104,0]);gw(i,'steps',[0]);gw(i,'attack',[0])
                gw(i,'health',[24]);gw(i,'invincible',[255]);gw(i,'room_changed',[1])
                apis[i].command('SET_INPUT 0 128 45')
            pump(45)
            def river_synced():
                if not all(gf(i,'room')==17 and gf(i,'peer_room')==17 and
                           apis[i].memory(sym('coop')+layout['coop_have_state'],1)[0] for i in range(2)):return False
                if {gf(i,'net_mode') for i in range(2)}!={1,2}:return False
                actors=[apis[i].memory(sym('game')+layout['enemies'],70) for i in range(2)]
                return all([(a[n*10+4],a[n*10+5]) for n in range(5)]==[(33,10),(33,10),(38,2),(38,2),(46,12)] for a in actors)
            until(river_synced,600,'river room-17 matching encounter')
            assert all(gf(i,'visited',4)&0x20000 for i in range(2))
            report['river_room17_travel']=True
            owner=0 if gf(0,'net_mode')==1 else 1;follower=owner^1
            actors=bytearray(apis[owner].memory(sym('game')+layout['enemies'],70))
            for n in range(4):actors[n*10+9]=255 if actors[n*10+5] else actors[n*10+9]
            actors[40:50]=bytes([168,0,80,0,46,12,0,0,1,0])
            gw(owner,'projectiles',[0]*32)
            gw(owner,'enemies',actors);gw(owner,'enemy_state',[0,0,0,0,2])
            until(lambda:any(apis[follower].memory(sym('game')+layout['projectiles'],32)[6+n*8]==3 for n in range(4)),600,'aimed source-20 projectile replication')
            report['shared_river_aimed_projectile']=True
            until(lambda:apis[follower].memory(sym('game')+layout['enemy_state']+4,1)[0] in (3,5,6,7),600,'surfacing phase replication')
            report['shared_river_surfacing_phase']=True
            pump(60)
            # Continue east on each player's own screen. This room places its
            # river creature in slot 3 and has a different bridge/surfacing mask.
            for i in range(2):
                write(i,'game',[240,0,104,0]);gw(i,'steps',[0]);gw(i,'attack',[0])
                gw(i,'health',[24]);gw(i,'invincible',[255])
                apis[i].command('SET_INPUT 0 128 45')
            pump(45)
            def grove_synced():
                if not all(gf(i,'room')==18 and gf(i,'peer_room')==18 and
                           apis[i].memory(sym('coop')+layout['coop_have_state'],1)[0] for i in range(2)):return False
                if {gf(i,'net_mode') for i in range(2)}!={1,2}:return False
                actors=[apis[i].memory(sym('game')+layout['enemies'],70) for i in range(2)]
                return all([(a[n*10+4],a[n*10+5]) for n in range(5)]==[(32,6),(32,6),(32,6),(46,12),(0,0)] for a in actors)
            until(grove_synced,600,'river-grove room-18 matching encounter')
            assert all(gf(i,'visited',4)&0x40000 for i in range(2))
            report['river_grove_room18_travel']=True
            owner=0 if gf(0,'net_mode')==1 else 1;follower=owner^1
            actors=bytearray(apis[owner].memory(sym('game')+layout['enemies'],70))
            for n in range(3):actors[n*10+9]=255 if actors[n*10+5] else actors[n*10+9]
            actors[30:40]=bytes([152,0,80,0,46,12,0,0,1,0])
            gw(owner,'projectiles',[0]*32);gw(owner,'enemies',actors)
            gw(owner,'enemy_state',[0,0,0,2,0])
            until(lambda:any(apis[follower].memory(sym('game')+layout['projectiles'],32)[6+n*8]==3 for n in range(4)),600,'grove slot-3 aimed projectile')
            report['grove_slot3_aimed_projectile']=True
            for i in range(2):
                write(i,'game',[240,0,104,0]);gw(i,'steps',[0]);gw(i,'attack',[0])
                gw(i,'health',[24]);gw(i,'invincible',[255])
                apis[i].command('SET_INPUT 0 128 45')
            pump(45)
            def coast_synced():
                if not all(gf(i,'room')==19 and gf(i,'peer_room')==19 and
                           apis[i].memory(sym('coop')+layout['coop_have_state'],1)[0] for i in range(2)):return False
                if {gf(i,'net_mode') for i in range(2)}!={1,2}:return False
                actors=[apis[i].memory(sym('game')+layout['enemies'],70) for i in range(2)]
                return all([(a[n*10+4],a[n*10+5]) for n in range(5)]==[(38,2),(46,12),(46,12),(51,6),(38,2)] for a in actors)
            until(coast_synced,600,'sea-coast matching encounter')
            assert all(gf(i,'visited',4)&0x80000 for i in range(2))
            report['sea_coast_room19_travel']=True
            owner=0 if gf(0,'net_mode')==1 else 1;follower=owner^1
            actors=bytearray(apis[owner].memory(sym('game')+layout['enemies'],70))
            for n in (0,1,2,4):actors[n*10+9]=255 if actors[n*10+5] else actors[n*10+9]
            actors[30:40]=bytes([152,0,96,0,51,6,2,0,32,0])
            gw(owner,'projectiles',[0]*32);gw(owner,'enemies',actors)
            gw(owner,'enemy_state',[0,5,5,12,0])
            until(lambda:any(apis[follower].memory(sym('game')+layout['projectiles'],32)[6+n*8]==4 for n in range(4)),600,'jumper peak-shot replication')
            report['shared_jumper_peak_shot']=True
            actors=bytearray(apis[owner].memory(sym('game')+layout['enemies'],70))
            actors[30:40]=bytes([188,0,247,255,51,6,2,0,14,255])
            gw(owner,'enemies',actors);gw(owner,'enemy_state',[0,5,5,(19<<3)|4,0])
            until(lambda:apis[follower].memory(sym('game')+layout['enemies']+32,2)==bytes([247,255]),600,'signed airborne Y replication')
            report['signed_airborne_y']=True
            gw(owner,'room',[18]);write(owner,'game',[136,0,104,0]);gw(owner,'room_changed',[1])
            until(lambda:gf(follower,'net_mode')==1 and gf(follower,'peer_room')==255,600,'airborne enemy authority handoff')
            assert apis[follower].memory(sym('game')+layout['enemies']+32,2)==bytes([247,255])
            assert apis[follower].memory(sym('game')+layout['enemy_state']+3,1)[0]==(19<<3)|4
            report['jumper_authority_handoff']=True
        if not args.extensions_only and not args.rocky_pass_only and not args.northern_grove_only and not args.mountain_road_only and not args.southern_extensions_only and not args.house_only:
            # Both independent screens enter the new western clearing through its
            # actual boundary, then agree on the complete seven-actor encounter.
            for i in range(2):
                gw(i,'room',[8]);gw(i,'health',[24]);gw(i,'invincible',[255]);write(i,'game',[24,0,24,0]);gw(i,'room_changed',[1])
                gw(i,'steps',[0]);gw(i,'attack',[0]);gw(i,'health',[24]);gw(i,'invincible',[255])
                apis[i].command('SET_INPUT 0 64 45')
            pump(45)
            def clearing_synced():
                if not all(gf(i,'room')==20 and gf(i,'peer_room')==20 and
                           apis[i].memory(sym('coop')+layout['coop_have_state'],1)[0] for i in range(2)):return False
                if {gf(i,'net_mode') for i in range(2)}!={1,2}:return False
                actors=[apis[i].memory(sym('game')+layout['enemies'],70) for i in range(2)]
                return all([(a[n*10+4],a[n*10+5]) for n in range(7)]==[(33,10)]*4+[(39,6)]*3 for a in actors)
            until(clearing_synced,600,'western clearing matching encounter')
            assert all(gf(i,'visited',4)&0x100000 for i in range(2))
            report['western_clearing_room20_travel']=True
            # The real guest swing addresses slot 6, then the room owner moves it
            # before delivery. Departure must carry that last-slot kill forward.
            owner=0 if gf(0,'net_mode')==1 else 1;follower=owner^1
            actors=bytearray(apis[owner].memory(sym('game')+layout['enemies'],70))
            for n in range(7):actors[n*10+9]=255 if actors[n*10+5] else actors[n*10+9]
            actors[60:70]=bytes([100,0,80,0,39,2,0,0,0,255]);gw(owner,'enemies',actors)
            until(lambda:apis[follower].memory(sym('game')+layout['enemies']+65,1)==b'\2',600,'seventh monster replicated')
            gw(follower,'health',[24]);gw(follower,'invincible',[255]);write(follower,'game',[100,0,104,0]);gw(follower,'direction',[0]);gw(follower,'attack',[0])
            apis[follower].command('SET_INPUT 0 256 2')
            until(lambda:apis[follower].memory(sym('coop')+layout['coop_count'],1)[0]>0,90,'seventh monster local axe contact')
            write(owner,'game',[220,0,144,0],layout['enemies']+60)
            until(lambda:all(apis[i].memory(sym('game')+layout['enemies']+65,1)==b'\0' for i in range(2)),600,'trusted seventh monster kill')
            until(lambda:not apis[follower].memory(sym('coop')+layout['coop_count'],1)[0],600,'seventh monster receipt')
            gw(owner,'room',[8]);write(owner,'game',[24,0,24,0]);gw(owner,'room_changed',[1])
            until(lambda:gf(follower,'net_mode')==1 and gf(follower,'peer_room')==255,600,'seven monster battle handoff')
            mask=int.from_bytes(apis[follower].memory(sym('game')+layout['defeated']+17,2),'little')
            assert mask&1024 and not apis[follower].memory(sym('game')+layout['enemies']+65,1)[0]
            write(owner,'game',[24,0,24,0]);gw(owner,'steps',[0]);gw(owner,'attack',[0]);gw(owner,'health',[24]);gw(owner,'invincible',[255])
            gw(owner,'paused',[0]);gw(owner,'dialog',[0]);gw(owner,'map_open',[0])
            apis[owner].command('SET_INPUT 0 64 45');pump(45)
            until(lambda:gf(owner,'room')==20 and gf(owner,'net_mode')==2 and apis[owner].memory(sym('coop')+layout['coop_have_state'],1)[0],600,'seven monster battle rejoin')
            assert not apis[owner].memory(sym('game')+layout['enemies']+65,1)[0]
            for i in range(2):
                gw(i,'health',[24]);gw(i,'invincible',[255]);gw(i,'paused',[0]);gw(i,'dialog',[0]);gw(i,'map_open',[0])
            report['seven_actor_trusted_hit_and_handoff']=True
            for i in range(2):
                gw(i,'health',[24]);gw(i,'invincible',[255]);write(i,'game',[112,0,152,0]);gw(i,'steps',[0]);gw(i,'attack',[0]);gw(i,'invincible',[255])
                apis[i].command('SET_INPUT 0 32 45')
            pump(45)
            def glade_synced():
                if not all(gf(i,'room')==21 and gf(i,'peer_room')==21 and
                           apis[i].memory(sym('coop')+layout['coop_have_state'],1)[0] for i in range(2)):return False
                if {gf(i,'net_mode') for i in range(2)}!={1,2}:return False
                actors=[apis[i].memory(sym('game')+layout['enemies'],70) for i in range(2)]
                return all([(a[n*10+4],a[n*10+5]) for n in range(5)]==[(39,6)]*4+[(0,0)] for a in actors)
            until(glade_synced,600,'southern glade matching encounter')
            assert all(gf(i,'visited',4)&0x200000 for i in range(2))
            report['southern_glade_room21_travel']=True
            for i in range(2):
                gw(i,'room',[20]);gw(i,'health',[24]);gw(i,'invincible',[255]);write(i,'game',[32,0,24,0]);gw(i,'room_changed',[1])
                gw(i,'steps',[0]);gw(i,'attack',[0]);gw(i,'health',[24]);gw(i,'invincible',[255])
                apis[i].command('SET_INPUT 0 16 45')
            pump(45)
            def junction_synced():
                if not all(gf(i,'room')==22 and gf(i,'peer_room')==22 and
                           apis[i].memory(sym('coop')+layout['coop_have_state'],1)[0] for i in range(2)):return False
                if {gf(i,'net_mode') for i in range(2)}!={1,2}:return False
                actors=[apis[i].memory(sym('game')+layout['enemies'],70) for i in range(2)]
                return all([(a[n*10+4],a[n*10+5]) for n in range(5)]==[(33,10)]*4+[(36,4)] for a in actors)
            until(junction_synced,600,'western junction matching encounter')
            assert all(gf(i,'visited',4)&0x400000 for i in range(2))
            report['western_junction_room22_travel']=True
            owner=0 if gf(0,'net_mode')==1 else 1;follower=owner^1
            actors=bytearray(apis[owner].memory(sym('game')+layout['enemies'],70))
            for n in range(4):actors[n*10+9]=255 if actors[n*10+5] else actors[n*10+9]
            actors[48]=1
            gw(owner,'projectiles',[0]*32);gw(owner,'enemies',actors)
            until(lambda:any(apis[follower].memory(sym('game')+layout['projectiles'],32)[6+n*8]==4 for n in range(4)),600,'flying enemy aimed projectile')
            report['shared_flyer_aimed_projectile']=True
            actors=bytearray(apis[owner].memory(sym('game')+layout['enemies'],70))
            for n in range(5):actors[n*10+9]=255 if actors[n*10+5] else actors[n*10+9]
            gw(owner,'enemies',actors)
            flight=apis[owner].memory(sym('game')+layout['fly'],10)
            until(lambda:apis[follower].memory(sym('game')+layout['fly'],10)==flight,600,'full flying steering state replication')
            report['shared_flyer_kinematics']=True
            gw(owner,'room',[20]);write(owner,'game',[32,0,24,0]);gw(owner,'room_changed',[1])
            until(lambda:gf(follower,'net_mode')==1 and gf(follower,'peer_room')==255,600,'flying enemy authority handoff')
            assert apis[follower].memory(sym('game')+layout['fly'],10)==flight
            report['flyer_authority_handoff']=True
            for i in range(2):
                apis[i].command('CLEAR_INPUT 0');gw(i,'room',[21]);gw(i,'room_changed',[1])
                gw(i,'health',[24]);gw(i,'invincible',[255]);write(i,'game',[240,0,24,0]);gw(i,'steps',[0]);gw(i,'attack',[0]);gw(i,'health',[24]);gw(i,'invincible',[255])
                apis[i].command('SET_INPUT 0 128 45')
            pump(45)
            def bend_synced():
                if not all(gf(i,'room')==23 and gf(i,'peer_room')==23 and
                           apis[i].memory(sym('coop')+layout['coop_have_state'],1)[0] for i in range(2)):return False
                if {gf(i,'net_mode') for i in range(2)}!={1,2}:return False
                actors=[apis[i].memory(sym('game')+layout['enemies'],70) for i in range(2)]
                return all([(a[n*10+4],a[n*10+5]) for n in range(5)]==[(39,6)]*2+[(32,6)]*3 for a in actors)
            until(bend_synced,600,'river bend matching encounter')
            assert all(gf(i,'visited',4)&0x800000 for i in range(2))
            report['river_bend_room23_travel']=True
            def defeat_mask(i,room):
                bit=room*7;shift=bit&7
                value=apis[i].memory(sym('game')+layout['defeated']+(bit>>3),2 if shift>1 else 1)
                return (int.from_bytes(value,'little')>>shift)&127
            owner=0 if gf(0,'net_mode')==1 else 1;follower=owner^1
            neighbors=[defeat_mask(i,24) for i in range(2)]
            actors=bytearray(apis[owner].memory(sym('game')+layout['enemies'],70))
            actors[:10]=bytes([100,0,80,0,39,2,0,0,255,255])
            for n in range(1,7):actors[n*10+9]=255 if actors[n*10+5] else actors[n*10+9]
            gw(owner,'enemies',actors)
            until(lambda:apis[follower].memory(sym('game')+layout['enemies']+5,1)==b'\2',600,'river bend trusted-hit target')
            gw(follower,'health',[24]);gw(follower,'invincible',[255]);write(follower,'game',[100,0,104,0]);gw(follower,'direction',[0]);gw(follower,'attack',[0])
            apis[follower].command('SET_INPUT 0 256 40')
            until(lambda:all(apis[i].memory(sym('game')+layout['enemies']+5,1)==b'\0' for i in range(2)),600,'packed high-room defeated flag')
            assert all(defeat_mask(i,23)&1 for i in range(2))
            assert [defeat_mask(i,24) for i in range(2)]==neighbors
            report['packed_high_room_trusted_kill']=True
            for i in range(2):
                apis[i].command('CLEAR_INPUT 0');gw(i,'health',[24]);gw(i,'invincible',[255]);write(i,'game',[24,0,24,0]);gw(i,'steps',[0]);gw(i,'attack',[0])
                apis[i].command('SET_INPUT 0 64 45')
            pump(45)
            until(lambda:all(gf(i,'room')==21 and gf(i,'peer_room')==21 for i in range(2)),600,'river bend return')
            for i in range(2):
                gw(i,'health',[24]);gw(i,'invincible',[255]);write(i,'game',[32,0,152,0]);gw(i,'steps',[0]);gw(i,'attack',[0]);gw(i,'health',[24]);gw(i,'invincible',[255])
                apis[i].command('SET_INPUT 0 32 45')
            pump(45)
            def shore_synced():
                if not all(gf(i,'room')==24 and gf(i,'peer_room')==24 and
                           apis[i].memory(sym('coop')+layout['coop_have_state'],1)[0] for i in range(2)):return False
                if {gf(i,'net_mode') for i in range(2)}!={1,2}:return False
                actors=[apis[i].memory(sym('game')+layout['enemies'],70) for i in range(2)]
                return all([(a[n*10+4],a[n*10+5]) for n in range(5)]==[(51,6),(39,6),(39,6),(0,0),(0,0)] for a in actors)
            until(shore_synced,600,'ocean shore matching encounter')
            assert all(gf(i,'visited',4)&0x1000000 for i in range(2))
            report['ocean_shore_room24_travel']=True
            report['fourth_visited_byte']=True
            for i in range(2):
                apis[i].command('CLEAR_INPUT 0');gw(i,'room',[16]);gw(i,'room_changed',[1])
                gw(i,'health',[24]);gw(i,'invincible',[255]);write(i,'game',[40,0,24,0]);gw(i,'steps',[0]);gw(i,'attack',[0]);gw(i,'health',[24]);gw(i,'invincible',[255])
                apis[i].command('SET_INPUT 0 16 45')
            pump(45)
            def statues_synced():
                if not all(gf(i,'room')==25 and gf(i,'peer_room')==25 and
                           apis[i].memory(sym('coop')+layout['coop_have_state'],1)[0] for i in range(2)):return False
                if {gf(i,'net_mode') for i in range(2)}!={1,2}:return False
                actors=[apis[i].memory(sym('game')+layout['enemies'],70) for i in range(2)]
                return all([(a[n*10+4],a[n*10+5]) for n in range(5)]==[(43,14)]*4+[(0,0)] for a in actors)
            until(statues_synced,600,'statue forest complete encounter')
            assert all(gf(i,'visited',4)&0x2000000 for i in range(2))
            owner=0 if gf(0,'net_mode')==1 else 1;follower=owner^1
            gw(owner,'enemies',[0]*70);gw(owner,'projectiles',[0]*32)
            gw(owner,'statues',[1,1])
            def statue_shot():
                shots=[apis[owner].memory(sym('game')+layout['projectiles']+j*8+4,3) for j in range(4)]
                return any(v[1]>0 and v[2]==3 for v in shots)
            until(statue_shot,900,'statue source-20 firing')
            report['statue_forest_room25_travel']=True
            report['statue_aimed_shots']=True
            actors=bytearray(70);gw(owner,'enemies',actors);gw(owner,'statue_freeze',[255])
            gw(owner,'statues',[37,119]);gw(owner,'burned',[0,0,0,0,0,16]+[0]*8)
            until(lambda:apis[follower].memory(sym('game')+layout['statues'],2)==bytes([37,119]) and
                         apis[follower].memory(sym('game')+layout['burned']+5,1)==bytes([16]),600,'statue freeze/45th floor mark replication')
            report['statue_timers_and_terrain']=True
            gw(owner,'room',[16]);write(owner,'game',[40,0,24,0]);gw(owner,'room_changed',[1])
            until(lambda:gf(follower,'net_mode')==1 and gf(follower,'peer_room')==255,600,'statue authority handoff')
            assert apis[follower].memory(sym('game')+layout['statues'],2)==bytes([37,119])
            report['statue_authority_handoff']=True
            for i in range(2):
                apis[i].command('CLEAR_INPUT 0');gw(i,'room',[25]);gw(i,'room_changed',[1])
                gw(i,'health',[24]);gw(i,'invincible',[255]);write(i,'game',[240,0,56,0]);gw(i,'steps',[0]);gw(i,'attack',[0]);gw(i,'health',[24]);gw(i,'invincible',[255])
                apis[i].command('SET_INPUT 0 128 45')
            pump(45)
            def clearing_synced():
                if not all(gf(i,'room')==26 and gf(i,'peer_room')==26 and
                           apis[i].memory(sym('coop')+layout['coop_have_state'],1)[0] for i in range(2)):return False
                if {gf(i,'net_mode') for i in range(2)}!={1,2}:return False
                return all([(a[n*10+4],a[n*10+5]) for n in range(5)]==[(43,14)]*2+[(41,8)]*3
                           for a in [apis[i].memory(sym('game')+layout['enemies'],70) for i in range(2)])
            until(clearing_synced,600,'forest clearing complete encounter')
            owner=0 if gf(0,'net_mode')==1 else 1;follower=owner^1
            cell=burn_rows[2].index(104);x=cell%16*16+8;y=cell//16*16+16
            actors=bytearray(apis[owner].memory(sym('game')+layout['enemies'],70))
            actors[:10]=bytes([x,0,y,0,43,14,0,0,0,0])
            for n in range(1,7):actors[n*10+9]=255 if actors[n*10+5] else actors[n*10+9]
            gw(owner,'enemies',actors);gw(owner,'enemy_state',[1,0,0,0,0]);gw(owner,'burned',[0]*14)
            seed=next(n for n in range(256) if (n*109+89)&255==224);gw(owner,'random',[seed])
            def high_mark(i):return apis[i].memory(sym('game')+layout['burned']+13,1)[0]&1
            until(lambda:high_mark(owner),120,'105th original ground mark')
            until(lambda:high_mark(follower),600,'shared 105th ground mark')
            report['forest_clearing_room26']=True;report['terrain_105th_bit']=True
            gw(owner,'room',[25]);write(owner,'game',[240,0,56,0]);gw(owner,'room_changed',[1])
            until(lambda:gf(follower,'net_mode')==1 and gf(follower,'peer_room')==255,600,'105-bit terrain authority handoff')
            assert high_mark(follower);report['terrain_105_bit_handoff']=True
            for i in range(2):
                gw(i,'room',[26]);gw(i,'room_changed',[1]);gw(i,'health',[24]);gw(i,'invincible',[255]);write(i,'game',[240,0,56,0]);gw(i,'steps',[0]);gw(i,'attack',[0]);gw(i,'health',[24]);gw(i,'invincible',[255])
                apis[i].command('SET_INPUT 0 128 45')
            pump(45)
            until(lambda:all(gf(i,'room')==27 and gf(i,'peer_room')==27 for i in range(2)),600,'eastern forest room 27')
            report['eastern_forest_room27']=True
            for i in range(2):
                gw(i,'health',[24]);gw(i,'invincible',[255]);write(i,'game',[152,0,152,0]);gw(i,'steps',[0]);gw(i,'attack',[0]);gw(i,'health',[24]);gw(i,'invincible',[255]);apis[i].command('SET_INPUT 0 32 45')
            pump(45)
            until(lambda:all(gf(i,'room')==11 and gf(i,'peer_room')==11 for i in range(2)),600,'upper northern woods')
            for i in range(2):
                gw(i,'health',[24]);gw(i,'invincible',[255]);write(i,'game',[24,0,64,0]);gw(i,'steps',[0]);gw(i,'attack',[0]);gw(i,'health',[24]);gw(i,'invincible',[255]);apis[i].command('SET_INPUT 0 64 45')
            pump(45)
            def temple_synced():
                if not all(gf(i,'room')==28 and gf(i,'peer_room')==28 and
                           apis[i].memory(sym('coop')+layout['coop_have_state'],1)[0] for i in range(2)):return False
                if {gf(i,'net_mode') for i in range(2)}!={1,2}:return False
                return all([(a[n*10+4],a[n*10+5]) for n in range(5)]==[(41,8)]*2+[(0,0)]*3
                           for a in [apis[i].memory(sym('game')+layout['enemies'],70) for i in range(2)])
            until(temple_synced,600,'temple approach complete encounter')
            owner=0 if gf(0,'net_mode')==1 else 1;follower=owner^1
            gw(owner,'projectiles',[0]*32);gw(owner,'statues',[1,1])
            until(statue_shot,900,'temple statue aimed firing')
            actors=bytearray(70);gw(owner,'enemies',actors);gw(owner,'statue_freeze',[255]);gw(owner,'statues',[37,119])
            until(lambda:apis[follower].memory(sym('game')+layout['statues'],2)==bytes([37,119]),600,'temple timer replication')
            gw(owner,'room',[11]);write(owner,'game',[24,0,64,0]);gw(owner,'room_changed',[1])
            until(lambda:gf(follower,'net_mode')==1 and gf(follower,'peer_room')==255,600,'temple statue authority handoff')
            assert apis[follower].memory(sym('game')+layout['statues'],2)==bytes([37,119])
            report['temple_approach_room28']=True;report['temple_statue_handoff']=True
            # Read paused emulated RAM; never advance fields during this audit.
        # New rooms use the existing protocol, including visited bit 31.
        def ready_player(i,x,y):
            apis[i].command('CLEAR_INPUT 0');write(i,'game',[x&255,x>>8,y&255,y>>8])
            for name,value in [('steps',0),('attack',0),('health',24),('invincible',255),('paused',0),('dialog',0),('map_open',0)]:gw(i,name,[value])
        def defeat_mask(i,room):
            bit=room*7;shift=bit&7
            value=apis[i].memory(sym('game')+layout['defeated']+(bit>>3),2 if shift>1 else 1)
            return (int.from_bytes(value,'little')>>shift)&127
        for parent,target,x,y,button,bx,by,back,expected,name in [
            (11,29,240,56,128,24,56,64,[(41,8)]*4+[(42,12)],'snake_grove'),
            (2,30,112,152,32,112,24,16,[(38,2)]*4+[(32,6)],'southern_field'),
            (24,31,240,40,128,24,40,64,[(38,2)]*3+[(39,6)],'eastern_shore'),
            (30,34,112,152,32,112,24,16,[(38,2)]*3+[(32,6)],'southern_meadow'),
            (33,35,112,24,16,112,152,32,[],'mountain_foot'),
            (34,36,240,56,128,24,56,64,[(38,2)]*2+[(32,6)]*3,'southern_road'),
            (36,38,240,56,128,24,56,64,[(32,6)]*3+[(38,2)]*2+[(39,6)],'southern_crossroads'),
            (36,39,112,152,32,112,24,16,[(38,2)]*2+[(39,6)],'southern_lowlands'),
            (38,40,112,152,32,112,24,16,[(32,6)]*2+[(38,2)]*3,'southern_copse'),
            (38,41,240,56,128,24,56,64,[(32,6)]+[(38,2)]*3,'eastern_road'),
            (17,32,80,24,16,80,152,32,[(33,10)]*3+[(35,2)],'rocky_pass'),
            (32,33,112,24,16,112,152,32,[(44,6)]*2+[(41,8)]*2,'northern_grove')]:
            if args.house_only:continue
            if args.southern_extensions_only and target not in (38,39,40,41):continue
            if args.mountain_road_only and target not in (35,36,38,39,40,41):continue
            if args.rocky_pass_only and target!=32:continue
            if args.northern_grove_only and target!=33:continue
            for i in range(2):
                gw(i,'room',[parent]);gw(i,'room_changed',[1]);ready_player(i,x,y)
                apis[i].command(f'SET_INPUT 0 {button} 45')
            pump(45)
            def scene_ready():
                if not all(gf(i,'room')==target and gf(i,'peer_room')==target and apis[i].memory(sym('coop')+layout['coop_have_state'],1)[0] for i in range(2)):return False
                if {gf(i,'net_mode') for i in range(2)}!={1,2}:return False
                actors=[apis[i].memory(sym('game')+layout['enemies'],70) for i in range(2)]
                return all([(v[j*10+4],v[j*10+5]) for j in range(7)]==expected+[(0,0)]*(7-len(expected)) for v in actors)
            until(scene_ready,600,name+' complete encounter')
            assert all(gf(i,'visited',8)&(1<<(target-3 if target>37 else target-2 if target>=34 else target-26 if target>=32 else target)) for i in range(2))
            owner=0 if gf(0,'net_mode')==1 else 1;follower=owner^1
            if target==31:
                visited=gf(follower,'visited',4)&0x7fffffff;gw(follower,'visited',visited.to_bytes(4,'little'))
                until(lambda:gf(follower,'visited',4)&0x80000000,600,'LIVE highest visited bit')
                report['live_visited_bit31']=True
            if target>=32:
                visit_bit=target-3 if target>37 else target-2 if target>=34 else target-26
                bit=1<<visit_bit
                visited=gf(follower,'visited',8)&~bit;gw(follower,'visited',visited.to_bytes(8,'little'))
                until(lambda:gf(follower,'visited',8)&bit,600,'LIVE reclaimed visit bit')
                report['live_exploration_bit'+str(visit_bit)]=True
            if not expected:
                for i in range(2):
                    ready_player(i,bx,by);apis[i].command(f'SET_INPUT 0 {back} 45')
                pump(45);assert all(gf(i,'room')==parent for i in range(2))
                report[name+'_travel_reentry_empty_encounter']=True
                print('Passed empty room',target,name,flush=True);continue
            slot=1 if target==33 else len(expected)-1;actor_at=layout['enemies']+slot*10
            actors=bytearray(apis[owner].memory(sym('game')+layout['enemies'],70))
            for j in range(7):
                if actors[j*10+5]:actors[j*10+9]=255
            actors[slot*10:slot*10+10]=bytes([100,0,80,0,expected[slot][0],2,0,0,64 if target==33 else 0,255]);gw(owner,'enemies',actors)
            write(owner,'game',[3 if target==33 else 0],layout['enemy_state']+slot)
            def trusted_target_ready():
                v=apis[follower].memory(sym('game')+actor_at,10)
                return v[:4]==bytes([100,0,80,0]) and v[5]==2 and v[9]>0 and apis[follower].memory(sym('game')+layout['enemy_state']+slot,1)==bytes([3 if target==33 else 0])
            until(trusted_target_ready,600,name+' trusted target')
            neighbor=(target+1)%len(ROOMS)
            neighbors=[defeat_mask(i,neighbor) for i in range(2)]
            ready_player(follower,100,104);gw(follower,'direction',[0]);apis[follower].command('SET_INPUT 0 256 2')
            def target_hit_queued():
                # Another nearby actor may be hit first by the same swing.
                # Move the intended target only after its own claim exists.
                queue=apis[follower].memory(sym('coop'),layout['coop_size'])
                head=queue[layout['coop_head']];count=queue[layout['coop_count']]
                return any(queue[layout['coop_pending']+((head+j)&7)*4:
                                 layout['coop_pending']+((head+j)&7)*4+2]==bytes([1,slot]) for j in range(count))
            until(target_hit_queued,90,name+' guest target axe')
            write(owner,'game',[220,0,144,0],actor_at)
            until(lambda:all(apis[i].memory(sym('game')+actor_at+5,1)==b'\0' for i in range(2)),600,name+' trusted kill')
            until(lambda:not apis[follower].memory(sym('coop')+layout['coop_count'],1)[0],600,name+' kill receipt')
            assert all(defeat_mask(i,target)&(1<<slot) for i in range(2))
            assert [defeat_mask(i,neighbor) for i in range(2)]==neighbors
            ready_player(owner,bx,by);apis[owner].command(f'SET_INPUT 0 {back} 45');pump(45)
            until(lambda:gf(owner,'room')==parent and gf(follower,'net_mode')==1 and gf(follower,'peer_room')==255,600,name+' actual exit and takeover')
            assert defeat_mask(follower,target)&(1<<slot)
            ready_player(owner,x,y);apis[owner].command(f'SET_INPUT 0 {button} 45');pump(45)
            until(lambda:gf(owner,'room')==target and gf(owner,'net_mode')==2 and apis[owner].memory(sym('coop')+layout['coop_have_state'],1)[0],600,name+' actual re-entry')
            assert not apis[owner].memory(sym('game')+actor_at+5,1)[0] and defeat_mask(owner,target)&(1<<slot)
            report[name+'_travel_trusted_kill_handoff_reentry']=True
            print('Passed new room',target,name,flush=True)
        if args.mountain_road_only or args.house_only:
            for i in range(2):
                gw(i,'room',[35]);gw(i,'room_changed',[1]);ready_player(i,112,152)
                apis[i].command('SET_INPUT 0 16 60')
            pump(100)
            until(lambda:all(gf(i,'room')==37 and gf(i,'peer_room')==37 and gf(i,'net_mode') in (1,2) for i in range(2)),600,'north house co-op entry')
            assert all(not any(apis[i].memory(sym('game')+layout['enemies'],70)[4::10]) for i in range(2))
            gw(0,'health',[5]);gw(0,'mana',[2]);gw(0,'apple',[1])
            gw(1,'health',[13]);gw(1,'mana',[7]);gw(1,'apple',[0]);gw(1,'coins',[29])
            for mask in (1,16,256,256):
                apis[0].command(f'SET_INPUT 0 {mask} 3');pump(3)
                apis[0].command('CLEAR_INPUT 0');pump(2)
            assert gf(0,'health')==24 and gf(0,'mana')==2 and gf(0,'apple')==0
            assert gf(1,'health')==13 and gf(1,'mana')==7 and gf(1,'apple')==0 and gf(1,'coins')==29
            report['golden_apple_personal_inventory_effect']=True
            for i in range(2):
                ready_player(i,136,152);apis[i].command('SET_INPUT 0 32 6')
            pump(30);assert all(gf(i,'room')==35 for i in range(2))
            report['north_house_entry_return_empty_battle']=True
        if args.northern_grove_only:
            # A personal defeat must remain visible to the living peer without
            # making the dead player a valid enemy target or ending the room.
            for i in range(2):ready_player(i,40+i*16,144)
            dead=0;living=1;gw(dead,'health',[0]);gw(dead,'death_timer',[90])
            pose_at=layout['peer_room']+3
            until(lambda:apis[living].memory(sym('game')+pose_at,1)[0]&192==192,80,'visible peer defeat pose')
            assert not gf(dead,'health') and gf(living,'health')==24
            until(lambda:not gf(dead,'death_timer') and not (apis[living].memory(sym('game')+pose_at,1)[0]&64),180,'peer Game Over pose')
            assert apis[living].memory(sym('game')+pose_at,1)[0]&128
            assert gf(living,'health')==24 and gf(living,'net_mode') in (1,2)
            report['personal_defeat_pose_and_surviving_peer_battle']=True
        if args.northern_grove_only:
            import binascii
            sessions=[int.from_bytes(api.memory(sym('coop')+layout['coop_session'],2),'little') for api in apis]
            for dead,saved in [(0,False),(1,True)]:
                living=dead^1
                for i in range(2):ready_player(i,40+i*16,144)
                gw(dead,'quests',list((0x4000|gf(dead,'quests',2)).to_bytes(2,'little')))
                gw(dead,'visited',list((0x80000000|gf(dead,'visited',4)).to_bytes(4,'little')))
                retained=defeat_mask(dead,33);assert retained
                killed_slot=next(slot for slot in range(7) if retained&(1<<slot))
                if saved:
                    stats=13|(7<<5)|(1<<10)|(1<<11)
                    checkpoint=bytearray(60);checkpoint[:7]=bytes([21,stats&255,stats>>8,11,2,1,0])
                    checkpoint[7]=1;checkpoint[11]=1;checkpoint[13]=1;checkpoint[30]=2
                    checkpoint[58:60]=binascii.crc_hqx(checkpoint[:58],65535).to_bytes(2,'little')
                    header=bytes([0x5a,0x55,1,32,1,1]+[0]*26)
                    apis[dead].command('WRITE_MEM EEPROM 0 '+' '.join(map(str,header+bytes([0x41,0x47])+checkpoint[:30]+bytes([0x42,0x47])+checkpoint[30:])))
                else:apis[dead].command('WRITE_MEM EEPROM 0 0 0')
                gw(dead,'health',[0]);gw(dead,'death_timer',[0]);pump(2)
                apis[dead].command('SET_INPUT 0 8 1');pump(1);apis[dead].command('CLEAR_INPUT 0')
                until(lambda:gf(dead,'health')>0 and gf(dead,'room')==(2 if saved else 3),180,'connected checkpoint retry')
                assert read(dead,'net_phase')==6 and gf(dead,'quests',2)&0x4000
                assert gf(dead,'visited',4)&0x80000000 and defeat_mask(dead,33)&retained==retained
                if saved:
                    assert gf(dead,'health')==13 and gf(dead,'mana')==7 and gf(dead,'coins')==11
                    assert gf(dead,'keys')==2 and gf(dead,'feather')==1 and gf(dead,'oil')==1
                    assert gf(dead,'quests',2)&1 and gf(dead,'visited',4)&1 and defeat_mask(dead,0)&1
                    assert gf(dead,'visited',8)&(1<<32) and defeat_mask(dead,34)&8
                else:assert gf(dead,'health')==24 and gf(dead,'coins')==0
                assert gf(living,'health')>0 and gf(living,'room')==33
                # Approach the living resident through the real northern gate.
                gw(dead,'room',[32]);gw(dead,'room_changed',[1]);ready_player(dead,112,24)
                apis[dead].command('SET_INPUT 0 16 45');pump(45);apis[dead].command('CLEAR_INPUT 0')
                until(lambda:gf(dead,'room')==33 and gf(dead,'net_mode')==2 and apis[dead].memory(sym('coop')+layout['coop_have_state'],1)[0],600,'retry return to resident battle')
                assert defeat_mask(dead,33)&retained==retained and not apis[dead].memory(sym('game')+layout['enemies']+killed_slot*layout['enemy_size']+5,1)[0]
                assert [int.from_bytes(api.memory(sym('coop')+layout['coop_session'],2),'little') for api in apis]==sessions
                report['saved_checkpoint_retry_same_connection' if saved else 'unsaved_retry_same_connection']=True
            # Retry while the partner is already in the fallback room.
            for i in range(2):
                gw(i,'room',[3]);gw(i,'room_changed',[1]);ready_player(i,80+i*16,112)
            pump(60)
            until(lambda:sorted(gf(i,'net_mode') for i in range(2))==[1,2] and all(apis[i].memory(sym('coop')+layout['coop_have_state'],1)[0] for i in range(2)),600,'same-room retry setup')
            apis[0].command('WRITE_MEM EEPROM 0 0 0');gw(0,'health',[0]);gw(0,'death_timer',[0]);pump(2)
            apis[0].command('SET_INPUT 0 8 1');pump(1);apis[0].command('CLEAR_INPUT 0')
            until(lambda:gf(0,'health')==24 and sorted(gf(i,'net_mode') for i in range(2))==[1,2] and all(apis[i].memory(sym('coop')+layout['coop_have_state'],1)[0] for i in range(2)),600,'same-room retry authority')
            assert [int.from_bytes(api.memory(sym('coop')+layout['coop_session'],2),'little') for api in apis]==sessions
            report['same_room_retry_authority_reentry']=True
        music=(BUILD/'GAWMUS.DAT').read_bytes();music_size=int.from_bytes(music[8:12],'little')
        assets=(BUILD/'GAWAST.DAT').read_bytes();sprite_off=int.from_bytes(assets[16:18],'little')*512;sprite_size=int.from_bytes(assets[18:20],'little')
        for api in apis:
            def spi(at,n):
                return b''.join(bytes(api.command(f'READ_MEM SPIRAM {at+j} {min(256,n-j)}')['values']) for j in range(0,n,256))
            assert spi(0,music_size)==music[512:512+music_size],'network staging damaged music'
            assert spi((music_size+31)&~31,sprite_size)==assets[sprite_off:sprite_off+sprite_size],'network staging damaged sprites'
            import struct
            collision_off,collision_size,_=struct.unpack_from('<HHH',assets,16+(assets[8]+1)*6)
            assert spi(110000,collision_size)==assets[collision_off*512:collision_off*512+collision_size],'network staging damaged collision bank'
            meta_off,meta_size,_=struct.unpack_from('<HHH',assets,16+(assets[8]+2)*6)
            assert spi(100000,meta_size)==assets[meta_off*512:meta_off*512+meta_size],'network staging damaged metadata bank'
            for slot_at,value in ((129312,60),):
                assert spi(slot_at,3)==bytes([value])*3,('SPI packet slot boundary',slot_at)
        report['spi_packet_staging_boundaries']=True;report['music_sprites_preserved_during_network']=True;report['collisions_preserved_during_network']=True
        # Capture the actual raw scanout, avoiding the reference SDL window's
        # texture-size screenshot path.
        for i in range(2):
            info=apis[i].command('SCREENSHOT_CAPTURE');data=bytearray()
            while len(data)<info['size']:
                data.extend(apis[i].command(f'SCREENSHOT_READ {len(data)} 4096')['values'])
            from PIL import Image
            from io import BytesIO
            Image.open(BytesIO(data)).save(OUT/f'players-{i}.png');apis[i].command('SCREENSHOT_CLEAR')

        stacks=[a.command('STACK_PROBE') for a in apis]
        gaps=[s['minimum_sp']+1-sym('__bss_end') for s in stacks];assert min(gaps)>=128,(gaps,stacks)
        report.update(passed=True,frames=field,stack_gap=gaps,lost_uart_reply_recovered=lost,
            delayed_records=lib.fixture_records(),dropped_records=lib.fixture_dropped(),duplicate_records=lib.fixture_duplicates(),
            uart_overruns=0,baud=57600,physical_hardware_tested=False,public_server_tested=False)
    except Exception as exc:
        report['error']=repr(exc)
        try:
            report['failure_state']=[{'game':list(api.memory(sym('game'),layout['size'])),'enemies':list(api.memory(sym('game')+layout['enemies'],70)),
                'states':list(api.memory(sym('game')+layout['enemy_state'],7)),
                'tx':api.command('READ_MEM SPIRAM 129056 128')['values'],
                'rx':api.command('READ_MEM SPIRAM 129184 128')['values']} for api in apis]
        except Exception:pass
        raise
    finally:
        (OUT/'results.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2),flush=True)
        for a in apis:a.close()
        for p in procs:
            p.terminate()
            try:p.wait(timeout=5)
            except subprocess.TimeoutExpired:p.kill();p.wait()
        for log in logs:log.close()

if __name__=='__main__':main()
