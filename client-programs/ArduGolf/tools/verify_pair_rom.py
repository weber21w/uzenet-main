#!/usr/bin/env python3
"""Two actual AVR ROMs through private TLS Room/Identity and authenticated UDP.

An ordinary controller shot tests animation and handoff. Short-putt fixtures
then exercise each real hole's physics, settlement, ACK, scorecard and final
results. This is not a full course played without fixtures or a hardware test.
"""
import argparse,json,os,re,shutil,struct,subprocess,sys,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--emulator-root',required=True,type=Path)
p.add_argument('--server-root',required=True,type=Path)
p.add_argument('--work',required=True,type=Path)
p.add_argument('--course',type=int,choices=[0,1],default=1)
p.add_argument('--cancel-check',action='store_true')
p.add_argument('--guard-bytes',type=int,choices=[32,64],default=64)
p.add_argument('--cadence-updates',type=int,choices=[0,128,256,512],default=0)
p.add_argument('--baud',type=int,choices=[9600,115200],default=9600)
a=p.parse_args();sys.path.insert(0,str(a.emulator_root/'tools'))
from uzenet_local import LocalNetwork,port
from cuzebox_api import CUzeBoxApi
network=LocalNetwork(a.server_root,a.work,baud=a.baud);apis=[];trace=[];cadence=[]
def cmd(i,text):
    r=apis[i].command(text);assert r.get('ok'),(i,text,r);return r
def memory(i,addr,n):return cmd(i,f'READ_MEM SRAM {addr} {n}')['values']
def read(i,name,n=1):return memory(i,symbols[name],n)
def val(i,name):return read(i,name)[0]
def put(i,addr,data):cmd(i,'WRITE_MEM SRAM '+str(addr)+' '+' '.join(map(str,data)))
def write(i,name,data):put(i,symbols[name],data)
def match(i,field,n=1):return memory(i,symbols['ag_online']+offsets[field],n)
def mval(i,field):return match(i,field)[0]
def phase(i):return read(i,'net',net_offset+1)[net_offset]
def button(i,mask):
    cmd(i,f'SET_INPUT 0 {mask} 16');time.sleep(.32);cmd(i,'CLEAR_INPUT 0');time.sleep(.26)
def wait(predicate,desc,seconds=35):
    end=time.monotonic()+seconds
    while time.monotonic()<end:
        if predicate():return
        if any(phase(i)==4 for i in range(len(apis))):raise AssertionError(('network error',desc))
        time.sleep(.04)
    raise AssertionError(('timeout',desc))
def online(i):
    write(i,'title_menu_index',[0])
    for _ in range(3):button(i,32)
    button(i,256);wait(lambda:val(i,'state')==11,'online lobby')
def ready_pair():
    wait(lambda:all(phase(i)==3 for i in range(2)),'firmware matchmaking',65)
    button(0,256);time.sleep(.2);assert all(val(i,'state')==11 for i in range(2))
    button(1,256);wait(lambda:all(val(i,'state')==2 for i in range(2)),'ready fence')
def agree():
    for name,n in [('owner',1),('finished',1),('turn',2),('positions',12),('strokes',2)]:
        assert match(0,name,n)==match(1,name,n),(name,match(0,name,n),match(1,name,n))
def check_cadence():
    if not a.cadence_updates:return
    for i in range(2):cmd(i,'PAUSE')
    raw=subprocess.check_output(['avr-nm',str(ROOT/'default/ArduGolf.elf')],text=True)
    program={row.split()[-1]:int(row.split()[0],16)//2 for row in raw.splitlines() if len(row.split())==3 and row.split()[1].lower()=='t'}
    start=program['AGFrame']*2
    asm=subprocess.check_output(['avr-objdump','-d','--start-address='+str(start),'--stop-address='+str(start+256),str(ROOT/'default/ArduGolf.elf')],text=True)
    call=re.search(r'^\s*([0-9a-f]+):.*\bcall\b[^\n]*<(?:ArduboyDisplay|Display)>',asm,re.M);assert call
    marker=int(call[1],16)//2+2
    for i in range(2):
        cmd(i,'LOGICAL CLEAR');cmd(i,f'LOGICAL CONFIG {program["AGFrame"]} {marker} 1 20000000 0')
        for name,n in [('ag_frame_vsync',1),('vsync_counter',2),('sync_phase',1),('sync_pulse',1)]:
            cmd(i,f'LOGICAL RANGE SRAM {symbols[name]} {n}')
        cmd(i,'LOGICAL INPUT 0 10000');cmd(i,f'LOGICAL START {a.cadence_updates}')
    for i in range(2):cmd(i,'RESUME')
    wait(lambda:all(cmd(i,'GET_STATE')['paused'] for i in range(2)),'online frame cadence',a.cadence_updates/15+20)
    for i in range(2):
        path=a.work.resolve()/f'cadence-shot-{i}.jsonl';cmd(i,'LOGICAL EXPORT '+str(path))
        rows=[bytes.fromhex(json.loads(line)['hex']) for line in path.read_text().splitlines()[1:]]
        assert len(rows)==a.cadence_updates
        intervals=[(y[0]-x[0])&255 for x,y in zip(rows,rows[1:])]
        first_line=val(i,'first_render_line')
        result={'client':i,'intervals':len(intervals),'missed_deadlines':sum(n!=2 for n in intervals),
                'unsafe_publish_completions':sum(row[0]!=row[1] or (row[3] and row[4]<253-first_line) for row in rows),
                'longest_interval_vsyncs':max(intervals)}
        cadence.append(result)
        cmd(i,'LOGICAL CLEAR')
    (a.work/'cadence-results.json').write_text(json.dumps(cadence,indent=2)+'\n')
    assert all(not r['missed_deadlines'] and not r['unsafe_publish_completions'] for r in cadence),cadence
    for i in range(2):cmd(i,'RESUME')
    print('PASS online shot/spectator cadence: every update used exactly two VSyncs',flush=True)
try:
    network.start()
    symbols={x.split()[-1]:int(x.split()[0],16)-0x800000 for x in subprocess.check_output(['avr-nm',str(ROOT/'default/ArduGolf.elf')],text=True).splitlines() if len(x.split())==3 and x.split()[1].lower() in ['b','d']}
    fields=['course','holes','hole','owner','finished','phase','shot_done','turn','positions','strokes','remote_total']
    layout=a.work/'layout.c';layout.write_text('#include "network/un_minimal.h"\n#include "data/ArduGolfMatch.h"\n#include <stddef.h>\nconst unsigned char layout[]={sizeof(UnMinimal)+26+17+17,'+','.join('offsetof(ag_match,'+k+')' for k in fields)+'};\n')
    subprocess.run(['avr-gcc','-mmcu=atmega644','-I'+str(ROOT),'-c',str(layout),'-o',str(a.work/'layout.o')],check=True)
    subprocess.run(['avr-objcopy','-j','.rodata','-O','binary',str(a.work/'layout.o'),str(a.work/'layout.bin')],check=True)
    raw=(a.work/'layout.bin').read_bytes();net_offset=raw[0];offsets=dict(zip(fields,raw[1:]))
    apiports=[]
    for i,record in enumerate(network.identities):
        cfg=record['config'];cfg.write_text(cfg.read_text().replace('ResidentBootloader=1','ResidentBootloader=0').replace('SpiRamPagesMode=8','SpiRamPagesMode=0'))
        rom_copy=cfg.parent/'ARDUGOLF.UZE';shutil.copy2(ROOT/'default/ArduGolf.uze',rom_copy)
        apiport=port();apiports.append(apiport)
        network.launch([a.emulator_root/'cuzebox','--headless','--config',cfg,'--api-port',apiport,rom_copy],cwd=cfg.parent,env={**os.environ,'SDL_AUDIODRIVER':'dummy','SDL_VIDEODRIVER':'dummy'},name=f'emulator-{i}')
        api=CUzeBoxApi(port=apiport);apis.append(api);api.wait_ready(20);cmd(i,'LOAD_SYMBOLS '+str(ROOT/'default/ArduGolf.elf'))
    (a.work/'api-ports.json').write_text(json.dumps(apiports))
    wait(lambda:all(val(i,'ag_course_count')==2 and val(i,'ag_num_levels')==18 and val(i,'g_coproc_info')==1 and val(i,'nframe')>=2 for i in range(2)),'course pack boot',30)
    print('PASS both AVR clients booted the single-UZE Classic/Serene pack',flush=True)
    for i in range(2):
        observed=[]
        for expected in [1,0]:
            button(i,128);wait(lambda:val(i,'ag_course_id')==expected,'course selection')
            observed.append(read(i,'levelext',21))
        assert observed[0]!=observed[1]
        if a.course:button(i,128)
        cmd(i,'SCREENSHOT '+str(a.work.resolve()/f'title-{i}.png'))
        put(i,symbols['__bss_end'],[165]*a.guard_bytes)
    if a.cancel_check:
        online(0);button(0,1);wait(lambda:val(0,'state')==0,'cancel waiting')
    online(0);online(1);ready_pair()
    seats={read(i,'net',net_offset+2)[net_offset+1]:i for i in range(2)};assert len(seats)==2
    ubrrs=[read(i,'net',net_offset+10)[net_offset+9] for i in range(2)]
    assert ubrrs in ([3,3],[23,23]),('expected 894886 (UBRR=3) or 149148 (UBRR=23)',ubrrs)
    wait(lambda:all(val(i,'ag_online_coproc_up')==1 and val(i,'nframe')>=2 for i in range(2)),'online coproc mux init',15)
    for i in range(2): cmd(i,'SCREENSHOT '+str(a.work.resolve()/f'online-{i}.png'))
    print('PASS course selection, TLS matchmaking, high-speed baud negotiation, PA7+0xA5 3D coproc mux, assigned seats and explicit ready fence',seats,ubrrs,flush=True)
    # Spectator's controller cannot take a turn.
    spectator=seats[1];button(spectator,256);assert match(0,'turn',2)==[0,0]
    # A spectator can toggle their guide locally without changing turn state.
    for i in range(2):
        turn_owner=match(i,'owner');enabled=val(i,'ag_preview_enabled')
        button(i,2);assert val(i,'ag_preview_enabled')==(enabled^1)
        assert match(i,'owner')==turn_owner
        button(i,2);assert val(i,'ag_preview_enabled')==enabled
    owner=seats[0]
    power_before=val(owner,'power_aim')
    button(spectator,0x410)
    assert val(owner,'power_aim')==power_before, 'spectator precision input changed owner power'
    button(owner,0x410)
    assert power_before<val(owner,'power_aim')<=power_before+12
    wait(lambda:read(owner,'power_aim')==read(spectator,'power_aim'),'spectator precision power preview')
    angle_before=int.from_bytes(bytes(read(owner,'yaw_aim',2)),'little')
    button(owner,0x880)
    angle_delta=(int.from_bytes(bytes(read(owner,'yaw_aim',2)),'little')-angle_before)&65535
    assert 0<angle_delta<512 and angle_delta%8==0, ('precision yaw step',angle_delta)
    wait(lambda:read(owner,'yaw_aim',2)==read(spectator,'yaw_aim',2),'spectator precision angle preview')
    print('PASS precision aim/power synchronization and spectator input isolation',flush=True)
    button(owner,128)
    wait(lambda:read(owner,'yaw_aim',2)==read(spectator,'yaw_aim',2),'spectator aim preview')
    print('ORDINARY_SHOT',{'yaw':int.from_bytes(bytes(read(owner,'yaw_aim',2)),'little'),'power':val(owner,'power_aim')},flush=True)
    # Keep one preview undelivered, then press A once. The intent must survive
    # the occupied carrier and launch after the spectator resumes consuming it.
    cmd(spectator,'PAUSE');time.sleep(.7)
    before=read(owner,'ball',6);button(owner,256)
    assert val(owner,'state')==2 and mval(owner,'shot_done')==1,'shot intent was discarded while preview busy'
    cmd(spectator,'RESUME')
    wait(lambda:read(owner,'ball',6)!=before,'normal shot moves active ball')
    check_cadence()
    wait(lambda:all(match(i,'turn',2)==[1,0] for i in range(2)),'normal shot settlement/ACK',70)
    agree();assert all(mval(i,'owner')==1 for i in range(2))
    print('PASS ordinary shot, spectator control suppression and confirmed turn handoff',flush=True)
    holes=2 if a.course else 18
    for h in range(holes):
        while mval(0,'finished')!=3:
            wait(lambda:all(mval(i,'phase')==0 and val(i,'state')==2 for i in range(2)),'aiming after handoff')
            agree();owner=mval(0,'owner');local=seats[owner];turn=match(0,'turn',2)
            # Position both copies of the active ball at the same real cup, then
            # shoot normally. Only shot owner publishes the resulting score/ball.
            cup=read(0,'levelext',21)[14:20]
            for i in range(2):
                cmd(i,'PAUSE');write(i,'ball',cup)
                put(i,symbols['ag_online']+offsets['positions']+owner*6,cup)
                write(i,'power_aim',[2]);cmd(i,'RESUME')
            button(local,256)
            wait(lambda:all(match(i,'turn',2)!=turn for i in range(2)),'short putt settlement/ACK',70)
            agree()
        wait(lambda:all(val(i,'state')==5 for i in range(2)),'both golfers completed hole')
        scores=match(0,'strokes',2)
        button(0,256);time.sleep(.1);assert val(0,'state')==5,'must wait for peer ready'
        button(1,256)
        wait(lambda:all(val(i,'state')==(12 if h==holes-1 else 2) for i in range(2)),'next-hole fence')
        if h<holes-1:assert all(mval(i,'owner')==((h+1)&1) for i in range(2))
        trace.append({'hole':h+1,'scores':scores});print(f'PASS paired hole {h+1}/{holes}',flush=True)
    time.sleep(.5)
    for i in range(2):
        cmd(i,'PAUSE')
        fb_sum=sum(sum(cmd(i,f'READ_MEM SPIRAM {offset} 192')['values']) for offset in range(0,5376,192))
        assert fb_sum>0,('blank results SPIRAM framebuffer',fb_sum)
        cmd(i,'SCREENSHOT '+str(a.work.resolve()/f'results-{i}.png'))
        cmd(i,'RESUME')
        assert memory(i,symbols['__bss_end'],a.guard_bytes)==[165]*a.guard_bytes,'stack guard'
        resume=864 if not a.course else 1032
        assert cmd(i,f'READ_MEM EEPROM {resume} 56')['values']==[255]*56,'online changed solo checkpoint'
    button(0,1);button(1,1);wait(lambda:all(val(i,'state')==0 for i in range(2)),'result exit')
    for i in range(2):online(i)
    ready_pair();button(0,12)
    # Disconnect intentionally enters error; do not use the normal error-checking wait.
    end=time.monotonic()+25
    while time.monotonic()<end and phase(1)!=4:time.sleep(.05)
    assert val(0,'state')==0 and phase(1)==4,'peer disconnect detection'
    raw_status=bytes(read(1,'net',net_offset)[net_offset-34:net_offset]).split(b'\0',1)[0].decode('ascii','replace')
    assert len(raw_status)>0,('expected UM_STATUS_TEXT on disconnect',raw_status)
    print('PASS disconnect UM_STATUS_TEXT:',repr(raw_status),flush=True)
    button(1,1);wait(lambda:val(1,'state')==0,'error exit')
    result={'passed':True,'course_id':a.course,'initial_baud':a.baud,'negotiated_ubrr':ubrrs,'disconnect_status_text':raw_status,'holes':trace,'ordinary_shots':1,'short_putt_fixtures':True,'tls_identity_room_udp':True,'alternating_spectator':True,'cancel_rejoin':a.cancel_check,'disconnect':True,'stack_guard_bytes':a.guard_bytes,'aim_preview':True,'retained_shot_press':True,'physical_hardware_tested':False}
    result['online_cadence']=cadence
    result['shooter_and_spectator_guide_toggle']=True
    result['precision_aim_sync_and_spectator_isolation']=True
    (a.work/'results.json').write_text(json.dumps(result,indent=2)+'\n')
    print('PASS final results, stack guard, solo-resume isolation, rejoin and disconnect',flush=True)
except Exception:
    for i in range(len(apis)):
        try:
            print('CLIENT',i,'state',read(i,'state',2),'match',read(i,'ag_online',27),'net',read(i,'net',net_offset+19),'serial',cmd(i,'SERIAL_STATUS'),flush=True)
            cmd(i,'SCREENSHOT '+str(a.work.resolve()/f'failure-{i}.png'))
        except Exception:pass
    raise
finally:
    for api in apis:api.close()
    network.stop()
