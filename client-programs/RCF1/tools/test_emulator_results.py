#!/usr/bin/env python3
"""Observe a real AI-driven UZE race, frozen finish frame, cue and analysis."""
import json,re,socket,time,sys,os
from pathlib import Path
R=Path(__file__).resolve().parents[1]
symbols=(R/'default/RcProAm.map').read_text().split('Linker script and memory map',1)[-1]
def address(name):
    m=re.search(r'\.(?:bss|data)\.'+name+r'\s+0x([0-9a-f]+)',symbols)
    if not m: m=re.search(r'0x([0-9a-f]+)\s+'+name+r'\s*$',symbols,re.M)
    assert m,name
    return int(m[1],16)-0x800000
with socket.create_connection(('127.0.0.1',int(os.environ.get('RCP_EMULATOR_PORT','24680'))),timeout=5) as connection:
    stream=connection.makefile('rwb'); json.loads(stream.readline())
    def command(s):
        stream.write((s+'\n').encode()); stream.flush()
        v=json.loads(stream.readline()); assert v.get('ok'),v; return v
    def read(name,n):
        base=address(name); data=[]
        for offset in range(0,n,128):
            data+=command(f'READ_MEM SRAM {base+offset} {min(128,n-offset)}')['values']
        return data
    if '--no-load' not in sys.argv: command('LOAD_ROM RUN '+(R/'default/RcProAm.uze').as_posix())
    assert command('GET_ROM_INFO')['name']=='RCF1','API is connected to a different game'
    deadline=time.monotonic()+300; laps=set(); frozen=False; black=False; finish_tiles=None
    while time.monotonic()<deadline:
        screen=read('ui',1)[0]&7
        phase=read('race_phase',1)[0]
        warmlo,warmhi,lap,notice=read('feedback',4)
        if screen==5 and phase in (2,3):
            assert read('spiram_adpcm_music_active',1)==[1]
            assert read('rcproam_vm_band_rows',1)==[1]
            assert read('rcp_late_prepares',1)==[0]
        if lap==1 and 0<warmlo+256*warmhi<=600: assert not any(read('pos_flash',4))
        if lap in (2,3) and notice and lap not in laps:
            laps.add(lap); command('SCREENSHOT '+(R/f'default/results-lap-{lap}.bmp').as_posix())
            print(f'PASS message lap {lap}',flush=True)
        if screen==5 and phase==4 and not frozen:
            time.sleep(0.25)
            assert read('gui_have',1)==[6],'FINISH label was not fully prepared'
            tiles=read('rcproam_vm_ram_tiles',2048)
            clock=read('results',2)
            command('SCREENSHOT '+(R/'default/results-frozen-finish.bmp').as_posix())
            time.sleep(0.35)
            assert tiles==read('rcproam_vm_ram_tiles',2048),'finish view was reblitted'
            assert clock==read('results',2),'race logic advanced during the finish cue'
            finish_tiles=tiles
            frozen=True; print('PASS finish image and race clock stay frozen during cue',flush=True)
        if screen==5 and phase==4 and frozen and read('render_lines_count',1)==[0]:
            black=True
            assert read('rcproam_vm_ready',1)==[0]
            tiles=read('rcproam_vm_ram_tiles',2048)
            if read('render_lines_count',1)==[0]:
                assert tiles==finish_tiles,'sprites changed during black-screen simulation'
            command('SCREENSHOT '+(R/'default/results-black-simulation.bmp').as_posix())
        if screen==6:
            assert frozen and black and laps=={2,3}
            assert read('render_lines_count',1)==[192]
            assert read('spiram_adpcm_music_active',1)==[1]
            time.sleep(0.2); state=read('results',47)
            totals=[state[4+i*2]+256*state[5+i*2] for i in range(4)]
            points=[state[28+i*2]+256*state[29+i*2] for i in range(4)]
            places=state[40:44]; assert sorted(places)==[1,2,3,4]
            assert points==[(10,6,4,2)[p-1] for p in places]
            assert state[45]==1
            command('SCREENSHOT '+(R/'default/race-analysis-emulator.bmp').as_posix())
            time.sleep(0.4)
            command('SCREENSHOT '+(R/'default/race-analysis-emulator-next.bmp').as_posix())
            print(f'PASS analysis: places {places}, total frames {totals}, points {points}',flush=True)
            command('SET_INPUT 0 8 12'); time.sleep(.3); command('CLEAR_INPUT 0'); time.sleep(.3)
            assert read('ui',1)[0]&7==1
            assert read('spiram_adpcm_music_active',1)==[1]
            print('PASS menu music resumes on analysis and remains active after returning to setup',flush=True)
            break
        time.sleep(0.01 if phase==4 else 0.12)
    else: raise SystemExit(f'FAIL timeout; screen={screen}, race phase={phase}, lap={lap}')
