#!/usr/bin/env python3
"""Frame-by-frame all-hole chat benchmark of an unmodified packaged AVR ROM.

Uses RAM fixtures for maps, camera positions and legal maximum-power velocities.
The real video, rendering, input and physics code runs unchanged. Transport is
idle; the isolated MG_KEY emulator fixture enables the actual keyboard GPIO poll.
"""
import argparse,bisect,hashlib,json,math,os,re,struct,subprocess,sys,tempfile,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def layout():
    fields=['state','mapIndex','balls','cam','playerCount','activePlayer','finishedMask','online','localSeat','strokes','chatEditing','chatLength','chatDraft','chatGuard','turnTimer','remoteValid','remoteMode','cursorVisible','cursorX','cursorY','cursorState','outgoingLength','incomingLength','syncStage','syncStarted','motionFrames','shotSequence','input']
    extra={'inputSize':'sizeof(MgInputState)','mapSize':'sizeof(MgMap)','ballSize':'sizeof(MgBall)','velocity':'offsetof(MgBall,velocity)','power':'offsetof(MgBall,power)','direction':'offsetof(MgBall,direction)','minVelocitySeconds':'offsetof(MgBall,minVelocitySeconds)','mapName':'offsetof(MgMap,name)','netNames':'offsetof(__typeof__(net),names)'}
    source=ROOT/'build/all_holes_layout.c'
    source.write_text('#include "MiniGolf.h"\n#include "MgNet.c"\n#include <stddef.h>\nconst u16 perf_layout[] PROGMEM={'+','.join(['offsetof(MgGame,'+f+')' for f in fields]+list(extra.values()))+'};\n')
    subprocess.run(['avr-gcc','-mmcu=atmega644','-DVIDEO_MODE=22','-I'+str(ROOT/'kernel'),'-I'+str(ROOT),'-c',str(source),'-o',str(ROOT/'build/all_holes_layout.o')],check=True)
    subprocess.run(['avr-objcopy','-j','.progmem.data','-O','binary',str(ROOT/'build/all_holes_layout.o'),str(ROOT/'build/all_holes_layout.bin')],check=True)
    data=(ROOT/'build/all_holes_layout.bin').read_bytes();assert len(data)==2*(len(fields)+len(extra))
    return dict(zip(fields+list(extra),struct.unpack('<'+'H'*(len(data)//2),data)))
def stats(samples):
    from perf_capture import summarize
    result=summarize([s['draws'] for s in samples])
    # Native traces do not assign each fixed-step update to a video field.
    # Independent whole-capture game counters are stored alongside stats.
    if all(s['ticks'] is not None for s in samples):
        result['game_updates']=sum(s['ticks'] for s in samples)
        result['game_updates_per_second']=round(result['game_updates']*60/len(samples),3) if samples else None
    return result
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator-root',required=True,type=Path)
    p.add_argument('--work',required=True,type=Path)
    p.add_argument('--view-frames',type=int,default=120)
    p.add_argument('--shot-frames',type=int,default=240)
    p.add_argument('--view-index',type=int,default=None,help='Debug: sample one 0-based 3x3 view')
    p.add_argument('--skip-views',action='store_true')
    p.add_argument('--shot-directions',type=int,default=3)
    p.add_argument('--profile',action='store_true',help='Collect per-function CPU cycles for each window')
    p.add_argument('--holes',type=int,nargs='*',default=list(range(1,10)))
    a=p.parse_args();a.work.mkdir(parents=True,exist_ok=False);sys.path.insert(0,str(a.emulator_root/'tools'))
    from cuzebox_api import CUzeBoxApi
    from test_uzenet_room import port
    offsets=layout();symbols={}
    for line in subprocess.check_output(['avr-nm','-n',str(ROOT/'build/MiniGolf.elf')],text=True).splitlines():
        parts=line.split()
        if len(parts)==3:symbols[parts[2]]=int(parts[0],16)
    functions={}
    if a.profile:
        for line in subprocess.check_output(['avr-nm','-S','-n',str(ROOT/'build/MiniGolf.elf')],text=True).splitlines():
            parts=line.split()
            if len(parts)==4:addr,size,kind,name=parts;has_size=int(size,16)>0
            elif len(parts)==3:addr,kind,name=parts;has_size=False
            else:continue
            if kind=='T' or (kind=='t' and has_size):functions[int(addr,16)//2]=name
    function_starts=sorted(functions)
    rom=(ROOT/'build/MINIGOLF.UZE').read_bytes();flash=rom[512:61952]
    start=symbols['Display'];disasm=subprocess.check_output(['avr-objdump','-d','--start-address='+str(start),'--stop-address='+str(start+128),str(ROOT/'build/MiniGolf.elf')],text=True)
    complete=int(re.search(r'^\s*([0-9a-f]+):.*\bret\b',disasm,re.M).group(1),16)//2;tick=symbols['MgTick']//2
    map_addr=symbols['mg_maps'];name_addr=symbols['mg_map_names'];sines=flash[symbols['mg_sin_q1']:symbols['mg_sin_q1']+65]
    def sin8(angle):
        q,i=(angle&255)>>6,angle&63
        return (1 if q<2 else -1)*sines[i if q in (0,2) else 64-i]
    profile_names=['Performance_Player_1','Performance_Player_2'];assert all(len(n)==20 for n in profile_names)
    report={'rom_sha256':hashlib.sha256(rom).hexdigest(),'build':json.loads((ROOT/'official-rom.json').read_text())['build'],
        'scope':'Unmodified packaged AVR ROM; RAM map/camera/shot fixtures; idle transport; real emulated P2 keyboard GPIO polling; 2 players; 35-character draft and all 6 text rows occupied',
        'method':'Native execution trace at completed framebuffer-copy returns, with video counter/state/camera snapshots; 9 camera views and 3 maximum-power shot directions per hole; full interior video fields measured; warmup excluded for aiming',
        'view_frames':a.view_frames,'shot_frames':a.shot_frames,'holes':[]}
    apiport=port();(a.work/'config.cfg').write_text('ResidentBootloader=0\n');log=(a.work/'emulator.log').open('w')
    process=subprocess.Popen([str(a.emulator_root/'cuzebox'),'--headless','--api-port',str(apiport),str(ROOT/'build/MINIGOLF.UZE')],cwd=a.work,stdout=log,stderr=log,env={**os.environ,'SDL_AUDIODRIVER':'dummy','SDL_VIDEODRIVER':'dummy'})
    api=CUzeBoxApi(port=apiport)
    try:
        api.wait_ready(15)
        def cmd(text):
            r=api.command(text);assert r.get('ok'),(text,r);return r
        cmd('LOAD_SYMBOLS '+str(ROOT/'build/MiniGolf.elf'));cmd('EMU_SET frame_limiter 0');cmd('MG_KEY 1')
        time.sleep(.1);base=cmd('READ_SYMBOL mg_game')['addr'];text_base=cmd('READ_SYMBOL vm22_text')['addr'];net_base=cmd('READ_SYMBOL net')['addr']
        def wait_paused():
            deadline=time.monotonic()+15
            while not cmd('GET_STATE')['paused']:
                assert time.monotonic()<deadline,'emulator failed to pause';time.sleep(.001)
        def run(n):cmd('RUN_FRAMES '+str(n));wait_paused()
        def patch(addr,data):
            for offset in range(0,len(data),64):cmd('WRITE_MEM SRAM '+str(addr+offset)+' '+' '.join(map(str,data[offset:offset+64])))
        def write(field,data):patch(base+offsets[field],data)
        def read(field,n=1):return cmd(f'READ_MEM SRAM {base+offsets[field]} {n}')['values']
        def at_tick():cmd('RUN_TO '+str(tick));wait_paused()
        def count(addr):return cmd(f'READ_PROFILE {addr} 1')['samples'][0]['hits']
        capture_index=0
        capture_counters={}
        def measure(n,motion=False):
            nonlocal capture_index,capture_counters
            capture_index+=1
            cmd('LOGICAL CLEAR');cmd(f'LOGICAL CONFIG {tick} {complete} 1 20000000 0')
            ranges=[(symbols['vsync_counter']-0x800000,2),(base+offsets['state'],2),(base+offsets['cam'],4),(base+offsets['chatEditing'],1)]
            for address,size in ranges:cmd(f'LOGICAL RANGE SRAM {address} {size}')
            cmd('LOGICAL INPUT 0 1000000')
            if a.profile:cmd('PROFILE CLEAR')
            start_frame=int.from_bytes(bytes(cmd(f"READ_MEM SRAM {symbols['vsync_counter']-0x800000} 2")['values']),'little')
            prev_draw=count(complete);prev_tick=count(tick)
            cmd('LOGICAL START 0');run(n);cmd('LOGICAL STOP')
            end_frame=int.from_bytes(bytes(cmd(f"READ_MEM SRAM {symbols['vsync_counter']-0x800000} 2")['values']),'little')
            last_draw,last_tick=count(complete),count(tick)
            path=a.work/f'trace-{capture_index:03d}.jsonl';cmd('LOGICAL EXPORT '+str(path.resolve()))
            rows=[json.loads(line) for line in path.read_text().splitlines()][1:]
            assert len(rows)==last_draw-prev_draw,(len(rows),last_draw-prev_draw)
            span=(end_frame-start_frame)&65535
            assert abs(span-n)<=1,(span,n)
            samples=[{'frame':i,'draws':0,'ticks':None} for i in range(1,span)]
            previous_state=8 if motion else 4
            for row in rows:
                data=bytes.fromhex(row['hex']);field=(int.from_bytes(data[:2],'little')-start_frame)&65535
                state=int.from_bytes(data[2:4],'little');camera=list(struct.unpack('<hh',data[4:8]));assert data[8]==1
                if 0<field<span:
                    sample=samples[field-1];sample['draws']+=1
                    if motion:sample.update(state_before=state,state_after=state,camera=camera)
            # Carry state across fields without a completed redraw. For motion
            # statistics only include the uninterrupted moving interval.
            for sample in samples:
                if motion:
                    if 'state_after' in sample:previous_state=sample['state_after']
                    else:sample.update(state_before=previous_state,state_after=previous_state)
            capture_counters={'video_frames':span,'game_updates':last_tick-prev_tick,
                'game_updates_per_second':round((last_tick-prev_tick)*60/span,3),
                'completed_redraws':last_draw-prev_draw,'trace':path.name}
            if a.profile:
                address=0;totals={}
                while address<32768:
                    batch=cmd(f'READ_PROFILE {address} 128')['samples']
                    for item in batch:
                        if item['cycles']:
                            index=bisect.bisect_right(function_starts,item['pc'])-1
                            if index>=0:
                                name=functions[function_starts[index]];totals[name]=totals.get(name,0)+item['cycles']
                    address+=len(batch)
                capture_counters['top_functions']=sorted(totals.items(),key=lambda item:-item[1])[:25]
            return samples
        def setup(hole,record,position):
            at_tick();data=bytearray(record)
            ptr=int.from_bytes(flash[name_addr+hole*2:name_addr+hole*2+2],'little');data[offsets['mapName']:offsets['mapName']+2]=struct.pack('<H',ptr)
            patch(base,data);write('state',struct.pack('<H',4));write('mapIndex',[hole])
            for field,value in [('playerCount',2),('activePlayer',0),('finishedMask',0),('online',1),('localSeat',0),('chatEditing',1),('chatLength',35),('chatGuard',1),('turnTimer',0),('remoteValid',0),('outgoingLength',0),('incomingLength',0),('syncStage',0),('cursorState',255)]:write(field,[value])
            write('motionFrames',bytes(2));write('shotSequence',bytes(2));write('input',bytes(offsets['inputSize']));write('cursorVisible',[1,0]);write('strokes',bytes([11]*18))
            write('chatDraft',b'www WWW maximum length chat message!'[:35]+b'\0')
            for seat,name in enumerate(profile_names):patch(net_base+offsets['netNames']+seat*21,name.encode()+b'\0')
            for row in range(2,5):patch(text_base+row*39,('Chat history row '+str(row)+' WWW www').ljust(39,'.').encode())
            for seat in range(2):
                ball=bytearray(offsets['ballSize']);x,y=position
                if seat:x,y=min(record[1]-3,x+8),min(record[2]-3,y+8)
                struct.pack_into('<ff',ball,0,x,y);struct.pack_into('<f',ball,offsets['power'],150);ball[offsets['direction']]=143
                patch(base+offsets['balls']+seat*offsets['ballSize'],ball)
        cmd('PROFILE ON')
        for number in a.holes:
            hole=number-1;record=flash[map_addr+hole*offsets['mapSize']:map_addr+(hole+1)*offsets['mapSize']]
            ptr=int.from_bytes(flash[name_addr+hole*2:name_addr+hole*2+2],'little');name=flash[ptr:flash.index(0,ptr)].decode('ascii')
            w,h=record[1:3];mx=w-128+5 if w>128 else 0;my=h-64+5 if h>64 else 0
            result={'hole':number,'name':name,'map_size':[w,h],'views':[],'shots':[]}
            view_index=0
            for cy in ([] if a.skip_views else [-5,(my-5)//2,my]):
                for cx in [-5,(mx-5)//2,mx]:
                    current_index=view_index;view_index+=1
                    if a.view_index is not None and current_index!=a.view_index:continue
                    setup(hole,record,(cx+64,cy+32));run(12)
                    assert cmd('READ_SYMBOL render_lines_count')['value']==176
                    samples=measure(a.view_frames);view={'camera':list(struct.unpack('<hh',bytes(read('cam',4)))),'stats':stats(samples),'counters':dict(capture_counters),'samples':samples};result['views'].append(view);print(f'  Hole {number} view {len(result["views"])}/9: {view["stats"]["redraws_per_second"]:.1f} fps',flush=True)
            tee=tuple(record[3:5]);cup=tuple(record[5:7]);direction=round(math.atan2(tee[1]-cup[1],cup[0]-tee[0])*256/(2*math.pi))&255
            for angle in [direction,(direction+32)&255,(direction-32)&255][:a.shot_directions]:
                setup(hole,record,tee);run(12);at_tick();write('state',struct.pack('<H',8))
                ball=base+offsets['balls'];patch(ball+offsets['velocity'],struct.pack('<ff',sin8(angle+64)*150/127,-sin8(angle)*150/127));patch(ball+offsets['direction'],[angle]);patch(ball+offsets['minVelocitySeconds'],bytes(4))
                samples=measure(a.shot_frames,True);moving=[s for s in samples if s['state_before']==8 and s['state_after']==8]
                result['shots'].append({'angle':angle,'power':150,'stats':stats(moving),'whole_window':stats(samples),'counters':dict(capture_counters),'samples':samples})
            result['minimum_aim_fps']=min((v['stats']['redraws_per_second'] for v in result['views']),default=None)
            result['minimum_motion_fps']=min((s['stats']['redraws_per_second'] for s in result['shots'] if s['stats']['sampled_video_frames']),default=None)
            report['holes'].append(result);(a.work/'results.json').write_text(json.dumps(report,indent=2)+'\n')
            print(f"Hole {number}: {name}: aiming min {result['minimum_aim_fps']} fps, motion min {result['minimum_motion_fps']} fps",flush=True)
        report['completed']=True;(a.work/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    finally:
        api.close();process.terminate();process.wait(5);log.close()
if __name__=='__main__':main()
