#!/usr/bin/env python3
"""Two real AVR ROMs through local mutual-TLS Room/Identity and authenticated UDP.

The first shots use normal controls. Short-putt fixtures then place both balls
near each real cup to exercise all nine holes and final results quickly.
"""
import argparse
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import time
import re
import math

ROOT=Path(__file__).resolve().parents[1]
def layout():
    fields=['state','activePlayer','localSeat','online','shotSequence','mapIndex','strokes','balls','finishedMask','outgoingLength','incomingLength','syncStage','input','cursorX','cursorY','cursorVisible','startScreenOptionIdx','setupOption','readyMask','turnTimer','remoteValid','remoteMode','remoteCursorX','remoteCursorY','remoteCursorVisible','cam','chatEditing','chatLength','chatDraft','chatGuard']
    extra=['sizeof(MgBall)','offsetof(MgBall,power)','offsetof(MgBall,direction)','offsetof(MgGame,map)+offsetof(MgMap,end)','sizeof(MgControlReport)']
    source=ROOT/'build/layout.c'
    source.write_text('#include "MiniGolf.h"\n#include "MgControls.h"\n#include <stddef.h>\nconst u16 layout[] PROGMEM={'+','.join('offsetof(MgGame,'+f+')' for f in fields)+','+','.join(extra)+'};\n')
    subprocess.run(['avr-gcc','-mmcu=atmega644','-DVIDEO_MODE=22','-I'+str(ROOT/'kernel'),'-I'+str(ROOT),'-c',str(source),'-o',str(ROOT/'build/layout.o')],check=True)
    subprocess.run(['avr-objcopy','-j','.progmem.data','-O','binary',str(ROOT/'build/layout.o'),str(ROOT/'build/layout.bin')],check=True)
    data=struct.unpack('<'+'H'*(len(fields)+len(extra)),(ROOT/'build/layout.bin').read_bytes())
    return dict(zip(fields+['ballSize','power','direction','cup','reportSize'],data))

def wire_packet(buttons,dx=0,dy=0):
    def axis(n):return (128 if n<0 else 0)|min(127,abs(n))
    extension=(axis(dy)<<8)|axis(dx)
    reversed_bits=int(f'{extension:016b}'[::-1],2)
    return buttons|(reversed_bits<<16)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator-root',required=True,type=Path)
    p.add_argument('--server-root',required=True,type=Path)
    p.add_argument('--work',required=True,type=Path)
    p.add_argument('--ordinary-shots',type=int,default=4,help='Use 0 for the separate nine-hole progression check')
    p.add_argument('--shots-only',action='store_true',help='Test ordinary shots and explicit disconnect instead of fixture holes')
    p.add_argument('--mixed-input',action='store_true',help='Use a legacy SNES mouse on one console and a combined pad/mouse report on the other')
    p.add_argument('--presentation-check',action='store_true',help='Verify named ready screen, native font pixels, turn banners and live aim/power presentation')
    p.add_argument('--fps-check',action='store_true',help='Trace live two-console redraw cadence on all holes with full chat; requires the keyboard emulator fixture')
    p.add_argument('--chat-check',action='store_true',help='Exercise Uzebus keyboard chat; requires tools/build_chat_emulator.py test fixture')
    p.add_argument('--cancel-check',action='store_true',help='Cancel the first waiting session with B and rejoin')
    args=p.parse_args();sys.path.insert(0,str(args.emulator_root/'tools'))
    from uzenet_local import LocalNetwork,port
    from cuzebox_api import CUzeBoxApi
    offsets=layout();network=LocalNetwork(args.server_root,args.work)
    apis=[];bases=[];trace=[];presentation={};guards=[];names=['Performance_Player_1','Performance_Player_2'] if args.fps_check else ['D3thAdd3r','Wide_wwwM']
    def cmd(i,text):
        r=apis[i].command(text);assert r.get('ok'),(text,r);return r
    def read(i,field,n=1):return cmd(i,f'READ_MEM SRAM {bases[i]+offsets[field]} {n}')['values']
    def value(i,field):return read(i,field)[0]
    def write(i,addr,data):cmd(i,'WRITE_MEM SRAM '+str(addr)+' '+' '.join(map(str,data)))
    def button(i,mask,player=0):
        cmd(i,f'SET_INPUT {player} {mask} 6');time.sleep(.16);cmd(i,f'CLEAR_INPUT {player}');time.sleep(.16)
    def wait(predicate,description,seconds=35):
        until=time.monotonic()+seconds
        while time.monotonic()<until:
            if predicate():return
            if any(value(i,'state')==14 for i in range(len(apis))):
                raise AssertionError(('Network error',description,[read(i,'state',32) for i in range(2)]))
            time.sleep(.05)
        raise AssertionError(('Timeout',description,[read(i,'state',32) for i in range(2)]))
    def agree():
        assert read(0,'strokes',18)==read(1,'strokes',18)
        assert read(0,'shotSequence',2)==read(1,'shotSequence',2)
        assert value(0,'activePlayer')==value(1,'activePlayer')
        for player in range(2):
            positions=[cmd(i,f'READ_MEM SRAM {bases[i]+offsets["balls"]+player*offsets["ballSize"]} 8')['values'] for i in range(2)]
            assert positions[0]==positions[1],positions
    def ball_value(i,field):
        active=value(i,'activePlayer')
        address=bases[i]+offsets['balls']+active*offsets['ballSize']
        if field=='direction':return cmd(i,f'READ_MEM SRAM {address+offsets["direction"]} 1')['values'][0]
        return struct.unpack('<f',bytes(cmd(i,f'READ_MEM SRAM {address+offsets["power"]} 4')['values']))[0]
    font=[]
    for line in (ROOT/'kernel/videoMode22/gfx.inc').read_text().splitlines():
        if '.byte' in line:font.extend(int(x,16) for x in re.findall(r'0x([0-9a-fA-F]+)',line))
    def framebuffer(i):
        running=not cmd(i,'GET_STATE')['paused']
        if running:cmd(i,'PAUSE')
        base=cmd(i,'READ_SYMBOL front_buffer')['addr']
        data=b''.join(bytes(cmd(i,f'READ_MEM SRAM {base+offset} 128')['values']) for offset in range(0,1024,128))
        if running:cmd(i,'RESUME')
        assert len(data)==1024
        return data
    def check_text(i,text,x,y):
        data=framebuffer(i)
        for letter,ch in enumerate(text):
            for row in range(8):
                bits=font[ord(ch)*8+row]
                for col in range(6):
                    px=x+letter*6+col;py=y+row
                    actual=bool(data[py*16+px//8]&(0x80>>(px&7)))
                    assert actual==bool(bits&(0x80>>col)),('font pixel',i,ch,px,py)
    try:
        network.start()
        for i,identity in enumerate(network.identities):
            config=identity['config'];config.write_text(config.read_text().replace('ResidentBootloader=1','ResidentBootloader=0'))
            profiles=bytearray(100)
            for local in range(4):profiles[local*25]=255
            encoded=names[i].encode();profiles[0]=len(encoded);profiles[1:1+len(encoded)]=encoded
            Path(str(config)+'.uzenet-profiles.bin').write_bytes(profiles)
            apiport=port()
            network.launch([args.emulator_root/'cuzebox','--headless','--config',config,'--api-port',apiport,ROOT/'build/MINIGOLF.UZE'],cwd=config.parent,
                           env={**os.environ,'SDL_AUDIODRIVER':'dummy','SDL_VIDEODRIVER':'dummy'},name=f'emulator-{i}')
            api=CUzeBoxApi(port=apiport);apis.append(api);api.wait_ready(20)
            cmd(i,'LOAD_SYMBOLS '+str(ROOT/'build/MiniGolf.elf'))
            bases.append(cmd(i,'READ_SYMBOL mg_game')['addr'])
            guard=int(next(line.split()[0] for line in subprocess.check_output(['avr-nm',str(ROOT/'build/MiniGolf.elf')],text=True).splitlines() if line.endswith(' __bss_end')),16)-0x800000;guards.append(guard)
            write(i,guard,[165]*128)
        time.sleep(1)
        for i in range(2):
            button(i,32);button(i,32);button(i,256);assert value(i,'state')==11
            button(i,32);button(i,256)
            if i==0 and args.cancel_check:
                time.sleep(1);button(i,1);wait(lambda:value(i,'state')==0,'B cancels waiting')
                button(i,32);button(i,32);button(i,256);button(i,32);button(i,256)
        wait(lambda:all(value(i,'state')==15 for i in range(2)),'named matchup screen',65)
        seats={value(i,'localSeat'):i for i in range(2)};assert len(seats)==2
        time.sleep(.15)
        if args.presentation_check:
            for i in range(2):
                check_text(i,names[seats[0]],4,18);check_text(i,names[seats[1]],4,37)
                cmd(i,'SCREENSHOT '+str(args.work.resolve()/f'matchup-{i}.bmp'))
            presentation['profile_names']=names
        button(seats[0],256)
        wait(lambda:all(value(i,'readyMask')==1 for i in range(2)),'first player ready')
        assert all(value(i,'state')==15 for i in range(2))
        button(seats[1],256)
        wait(lambda:all(value(i,'state')==4 for i in range(2)),'both players ready')
        if args.presentation_check:
            name=names[seats[0]]+"'s Turn"
            check_text(seats[0],name,(128-len(name)*6)//2,28)
            cmd(seats[0],'SCREENSHOT '+str(args.work.resolve()/'turn-banner.bmp'))
            presentation['turn_banner']=name
        print('Matched two authenticated AVR clients:',seats,flush=True)
        if args.presentation_check:
            owner=seats[0];watcher=seats[1]
            wait(lambda:all(value(i,'turnTimer')==0 for i in range(2)),'turn banner clears')
            cmd(owner,f'SET_INPUT 0 {wire_packet(64,7,-5)} 6');time.sleep(.2);cmd(owner,'CLEAR_INPUT 0');time.sleep(.2)
            target=ball_value(owner,'direction')
            wait(lambda:value(watcher,'remoteValid')==1 and value(watcher,'remoteMode')==0 and ball_value(watcher,'direction')==target,'live aim direction')
            assert read(owner,'cursorX')[0]==value(watcher,'remoteCursorX')
            assert read(owner,'cursorY')[0]==value(watcher,'remoteCursorY')
            a,b=framebuffer(owner),framebuffer(watcher)
            for y in range(8):
                for x in range(26):
                    assert bool(a[y*16+x//8]&(128>>(x&7)))==bool(b[y*16+x//8]&(128>>(x&7))),('live HUD pixel',x,y)
            cmd(watcher,'SCREENSHOT '+str(args.work.resolve()/'watching-aim.bmp'))
            cmd(owner,'SET_INPUT 0 33280 240') # legacy left mouse button
            wait(lambda:value(owner,'state')==5 and value(watcher,'remoteMode')==1,'live power selection')
            assert value(watcher,'state')==4 and not any(read(watcher,'strokes',18))
            power1=ball_value(watcher,'power');time.sleep(.2);power2=ball_value(watcher,'power')
            assert power1!=power2 and 20<=power1<=150 and 20<=power2<=150
            cmd(watcher,'SCREENSHOT '+str(args.work.resolve()/'watching-power.bmp'))
            presentation.update(live_direction=target,power_samples=[power1,power2],live_cursor=True,hud_pixels_agree=True)
            cmd(owner,'CLEAR_INPUT 0')
            wait(lambda:all(value(i,'state')==4 for i in range(2)) and read(0,'shotSequence',2)==[1,0],'presentation shot reconciliation')
            agree();print('Confirmed named matchup, ready gate, banner and live aim/cursor/angle/power',flush=True)
        chat_result={}
        if args.chat_check:
            # Fixture API adds bytes to the emulator adapter queue. The ROM
            # still discovers the adapter, clocks actual GPIO and decodes PS/2.
            def keys(i,*scans):cmd(i,'MG_KEY 1 '+' '.join(str(n) for n in scans))
            def key(i,scan):keys(i,scan,240,scan)
            letters={'a':28,'b':50,'c':33,'d':35,'e':36,'f':43,'g':52,'h':51,'i':67,'j':59,'k':66,'l':75,'m':58,'n':49,'o':68,'p':77,'q':21,'r':45,'s':27,'t':44,'u':60,'v':42,'w':29,'x':34,'y':53,'z':26,' ':41}
            def type_text(i,text):
                scans=[]
                for ch in text:scans.extend([letters[ch],240,letters[ch]])
                keys(i,*scans)
            text_bases=[cmd(i,'READ_SYMBOL vm22_text')['addr'] for i in range(2)]
            def panel(i,row):return bytes(cmd(i,f'READ_MEM SRAM {text_bases[i]+row*39} 39')['values']).decode('ascii')
            owner=seats[value(0,'activePlayer')];watcher=owner^1
            message='www mm chat abcdefghijklmnopqrstuvwx'[:35]
            key(watcher,90);wait(lambda:value(watcher,'chatEditing')==1,'keyboard Enter opens chat')
            type_text(watcher,message+'z')
            wait(lambda:value(watcher,'chatLength')==len(message),'keyboard reaches message cap')
            # Drain the final break bytes and ignored over-limit key before
            # testing Backspace. Length 34 also occurs while initially typing.
            target=cmd(watcher,'GET_STATE')['frame']+12
            cmd(watcher,f'WAIT_FRAME {target} 120')
            key(watcher,102)
            wait(lambda:value(watcher,'chatLength')==len(message)-1,'bounded keyboard message and backspace')
            type_text(watcher,message[-1]);wait(lambda:value(watcher,'chatLength')==len(message),'final keyboard character')
            expected=message.encode()
            assert bytes(read(watcher,'chatDraft',len(message)))==expected
            cmd(watcher,'SCANLINE_PROFILE ENABLE');time.sleep(.1)
            assert cmd(watcher,'READ_SYMBOL render_lines_count')['value']==176
            raster=cmd(watcher,'SCANLINE_PROFILE ROWS 176 55')['rows']
            assert all(r['valid'] and r['line_cycles']==1820 and not r['overrun'] for r in raster)
            # Owner can shoot while spectator types; Return submits in motion.
            button(owner,0x8200 if args.mixed_input and owner==seats[0] else 256)
            wait(lambda:value(owner,'state')==8,'shot starts while opponent types')
            assert value(watcher,'chatEditing')==1
            key(watcher,90)
            wait(lambda:all(panel(i,4).startswith(message) for i in range(2)),'chat delivered across shot transition')
            assert names[watcher] in panel(owner,3)
            cmd(owner,'SCREENSHOT '+str(args.work.resolve()/'chat-received.bmp'))
            wait(lambda:all(value(i,'state')==4 for i in range(2)),'chat-time shot reconciliation');agree()
            # Reverse direction, preserve shifted wide letters, then cancel a draft.
            key(owner,90);wait(lambda:value(owner,'chatEditing')==1,'reverse chat entry')
            keys(owner,18,29,240,29,240,18) # Shift + w, release both
            type_text(owner,' nice putt')
            wait(lambda:value(owner,'chatLength')==11,'shifted keyboard text')
            key(owner,90);wait(lambda:panel(watcher,4).startswith('W nice putt'),'reverse chat delivery')
            key(owner,90);type_text(owner,'cancel');key(owner,118)
            wait(lambda:value(owner,'chatEditing')==0 and value(owner,'chatLength')==0,'Escape discards draft')
            assert cmd(owner,'READ_SYMBOL render_lines_count')['value']==168
            cmd(watcher,'SCREENSHOT '+str(args.work.resolve()/'chat-panel.bmp'))
            chat_result={'passed':True,'wire':'Uzebus GPIO + PS/2 set 2','message':message,'maximum_characters':35,'bidirectional':True,'during_shot':True,'backspace_escape_shift':True,'scanline_cycles':1820,'editing_scanlines':176,'closed_scanlines':168}
            print('Confirmed keyboard wire input, bounded bidirectional chat during a shot, backspace/Shift/Escape and stable split scanout',flush=True)
        sequence_base=int.from_bytes(bytes(read(0,'shotSequence',2)),'little')
        for shot in range(args.ordinary_shots):
            owner=seats[value(0,'activePlayer')]
            if args.mixed_input:
                cmd(owner,f'SET_INPUT 0 {wire_packet(0x8000 if owner==seats[0] else 64,7,-5)} 6')
                cmd(owner^1,f'SET_INPUT 0 {wire_packet(64,12,3)} 6')
                time.sleep(.2)
                cmd(owner,'CLEAR_INPUT 0');cmd(owner^1,'CLEAR_INPUT 0');time.sleep(.1)
                button(owner,0x8200 if owner==seats[0] else 256)
            else:button(owner,256)
            expected_sequence=(sequence_base+shot+1)&65535
            wait(lambda:all(value(i,'state')==4 for i in range(2)) and int.from_bytes(bytes(read(0,'shotSequence',2)),'little')==expected_sequence,'shot reconciliation')
            agree();trace.append({'shot':shot+1,'scores':read(0,'strokes',18)})
            print('Confirmed ordinary shot',shot+1,flush=True)
        if args.shots_only:
            button(0,12)
            until=time.monotonic()+15
            while value(0,'state')!=0 or value(1,'state')!=14:
                assert time.monotonic()<until,'explicit disconnect did not propagate';time.sleep(.05)
            button(1,256)
            assert value(1,'state')==0
            for i,guard in enumerate(guards):assert cmd(i,f'READ_MEM SRAM {guard} 128')['values']==[165]*128,'stack crossed low-memory guard'
            result={'chat':chat_result,'stack_guard_bytes':128,'passed':True,'identity_service':'real','ordinary_shots':args.ordinary_shots+bool(args.presentation_check)+bool(args.chat_check),'mixed_mouse_and_pad':args.mixed_input,'explicit_disconnect':True,'waiting_B_cancel':args.cancel_check,'presentation':presentation,'trace':trace}
            (args.work/'result.json').write_text(json.dumps(result,indent=2)+'\n')
            print('PASS: ordinary paired AVR shots, canonical positions/scores, explicit leave, peer notification and return to menu',flush=True)
            return
        fps_results=[]
        if args.fps_check:
            from perf_capture import PerfCapture
            captures=[PerfCapture(apis[i],ROOT,bases[i],offsets) for i in range(2)]
            for i in range(2):cmd(i,'MG_KEY 1')
            def full_chat(i,enabled):
                write(i,bases[i]+offsets['chatEditing'],[int(enabled)])
                write(i,bases[i]+offsets['chatGuard'],[int(enabled)])
                write(i,bases[i]+offsets['chatLength'],[35 if enabled else 0])
                write(i,bases[i]+offsets['chatDraft'],b'www WWW maximum length chat message!'[:35]+b'\0')
            def capture_pair(label,frames=180):
                for i in range(2):cmd(i,'PAUSE')
                for i in range(2):captures[i].start(args.work/(label+f'-client-{i}.jsonl'))
                for i in range(2):cmd(i,'RESUME')
                deadline=time.monotonic()+60
                while ((captures[0].frame()-captures[0].begin)&65535)<frames:
                    assert time.monotonic()<deadline,'performance capture timed out';time.sleep(.05)
                for i in range(2):cmd(i,'PAUSE')
                result=[c.stop() for c in captures]
                for i in range(2):cmd(i,'RESUME')
                return result
        for hole in range(9):
            wait(lambda:all(value(i,'state')==4 for i in range(2)),'hole aiming')
            assert value(0,'mapIndex')==hole and value(1,'mapIndex')==hole
            if args.fps_check:
                for i in range(2):
                    cmd(i,'PAUSE');full_chat(i,True);cmd(i,'RESUME')
                time.sleep(.3)
                aiming=capture_pair(f'hole-{hole+1}-aiming')
                owner=seats[value(0,'activePlayer')]
                cmd(owner,'PAUSE');full_chat(owner,False);cmd(owner,'RESUME')
                cmd(owner,'SET_INPUT 0 256 600')
                wait(lambda:value(owner,'state')==5,'power selection before performance shot')
                cmd(owner,'PAUSE')
                ball=bases[owner]+offsets['balls']+value(owner,'activePlayer')*offsets['ballSize']
                xy=struct.unpack('<ff',bytes(cmd(owner,f'READ_MEM SRAM {ball} 8')['values']));cup=read(owner,'cup',2)
                angle=round(math.atan2(xy[1]-cup[1],cup[0]-xy[0])*256/(2*math.pi))&255
                write(owner,ball+offsets['direction'],[angle]);write(owner,ball+offsets['power'],struct.pack('<f',150))
                cmd(owner,'CLEAR_INPUT 0');cmd(owner,'RESUME')
                wait(lambda:value(owner,'state')==8,'maximum-power performance shot')
                cmd(owner,'PAUSE');full_chat(owner,True);cmd(owner,'RESUME')
                moving=capture_pair(f'hole-{hole+1}-moving')
                wait(lambda:all(value(i,'state') in (4,9) for i in range(2)),'performance shot settlement')
                for i in range(2):cmd(i,'PAUSE');full_chat(i,False);cmd(i,'RESUME')
                fps_results.append({'hole':hole+1,'aiming':aiming,'shot':moving})
                (args.work/'fps-results.json').write_text(json.dumps({'rom_build':json.loads((ROOT/'official-rom.json').read_text())['build'],'scope':'Real paired AVR ROMs, TLS/UDP Uzenet, full 35-character chat input on both clients, 20-character profile names, emulated P2 keyboard adapters','holes':fps_results},indent=2)+'\n')
                print('Performance hole',hole+1,'aim',[r['all']['redraws_per_second'] for r in aiming],'moving',[r['moving']['redraws_per_second'] if r['moving'] else None for r in moving],flush=True)
            for putt in range(2):
                if all(value(i,'state')==9 for i in range(2)):break
                active=value(0,'activePlayer');owner=seats[active]
                # Put each active ball three pixels left of the real cup.
                for i in range(2):
                    cmd(i,'PAUSE');cup=read(i,'cup',2)
                    ball=bases[i]+offsets['balls']+active*offsets['ballSize']
                    write(i,ball,struct.pack('<ff',cup[0]-3,cup[1]))
                    write(i,ball+offsets['direction'],[0]);cmd(i,'RESUME')
                button(owner,0x8200 if args.mixed_input and owner==seats[0] else 256)
                expected=9 if (value(0,'finishedMask') | (1<<active))==3 else 4
                wait(lambda:all(value(i,'state')==expected for i in range(2)),f'hole {hole+1} putt {putt+1}')
                agree()
            cmd(0,'SCREENSHOT '+str(args.work.resolve()/f'hole-{hole+1}.bmp'))
            button(seats[0],0x8200 if args.mixed_input else 256)
            print('Confirmed fixture hole',hole+1,flush=True)
        wait(lambda:all(value(i,'state')==10 for i in range(2)),'final scores')
        button(seats[0],0x8200 if args.mixed_input else 256)
        wait(lambda:all(value(i,'state')==0 for i in range(2)),'agreed return to title')
        result={'passed':True,'identity_service':'real','ordinary_shots':args.ordinary_shots,'mixed_mouse_and_pad':args.mixed_input,'short_putt_fixture_holes':9,'trace':trace}
        (args.work/'result.json').write_text(json.dumps(result,indent=2)+'\n')
        print('PASS: UART-v4 entry, real TLS/Identity, matchmaking, canonical positions, nine short-putt fixture holes, final results and agreed exit',flush=True)
    finally:
        for api in apis:api.close()
        network.stop()
if __name__=='__main__':main()
