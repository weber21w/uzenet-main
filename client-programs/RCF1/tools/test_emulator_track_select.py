"""Verify all seven previews, selector wrap, and an actual Track 07 race."""
import json,re,socket,time,os
from pathlib import Path
R=Path(__file__).resolve().parents[1]
symbols=(R/'default/RcProAm.map').read_text().split('Linker script and memory map',1)[-1]
def address(name):
    match=re.search(r'\.(?:bss|data)\.'+name+r'\s+0x([0-9a-f]+)',symbols)
    if not match: match=re.search(r'0x([0-9a-f]+)\s+'+name+r'\s*$',symbols,re.M)
    assert match,name
    return int(match[1],16)-0x800000
with socket.create_connection(('127.0.0.1',int(os.environ.get('RCP_EMULATOR_PORT','24680'))),timeout=5) as connection:
    stream=connection.makefile('rwb'); json.loads(stream.readline())
    def command(s):
        stream.write((s+'\n').encode()); stream.flush()
        result=json.loads(stream.readline()); assert result.get('ok'),result; return result
    def read(name,n=1): return command(f'READ_MEM SRAM {address(name)} {n}')['values']
    assert command('GET_ROM_INFO')['name']=='RCF1','API is connected to a different game'
    def press(button):
        command(f'SET_INPUT 0 {button} 12'); time.sleep(.3)
        command('CLEAR_INPUT 0'); time.sleep(.3)
    deadline=time.monotonic()+30
    while read('rcproam_vm_ready')!=[1]:
        assert time.monotonic()<deadline,'SD assets did not finish loading'
        time.sleep(.1)
    assert read('ui')[0]&7==0,'start at the title of a freshly booted release'
    assert read('spiram_adpcm_music_active')==[1]
    press(8); assert read('ui')[0]&7==1
    assert read('spiram_adpcm_music_active')==[1]
    press(8); assert read('ui')[0]&7==2
    for track in range(7):
        assert read('ui',6)[5]==track
        assert read('spiram_adpcm_music_active')==[1]
        bank=0x12+track*2
        assert read('rcp_track_bank')[0]==bank
        digits=command(f'READ_MEM SPIRAM {(bank<<16)+0x4616} 2')['values']
        assert digits==[0,track+1],digits
        command('SCREENSHOT '+(R/f'default/track-select-{track+1}.bmp').as_posix())
        if track<6: press(128)
    press(128); assert read('ui',6)[5]==0
    press(64); assert read('ui',6)[5]==6
    press(8); assert read('ui')[0]&7==7
    press(8); assert read('ui')[0]&7==5
    assert read('race_phase')==[255]
    progress=read('race_prog',8); cameras=set(); deadline=time.monotonic()+8
    command('SET_INPUT 0 1 360')
    while read('race_phase')==[255]:
        assert time.monotonic()<deadline,'flyby did not finish'
        assert read('race_prog',8)==progress,'cars moved during flyby'
        assert read('results',2)==[0,0],'race clock started during flyby'
        assert read('rcproam_vm_band_rows')==[0],'countdown banner appeared during flyby'
        assert read('spiram_adpcm_music_active')==[1]
        state=read('rcproam_vm',12); cameras.add(tuple(state[8:12]))
        time.sleep(.08)
    command('CLEAR_INPUT 0')
    assert len(cameras)>20,'flyby camera did not tour the track'
    assert read('spiram_adpcm_music_active')==[0]
    assert read('spiram_adpcm_sfx_active')==[1]
    assert read('race_phase')==[0]
    time.sleep(6)
    assert read('ui')[0]&7==5 and read('rcproam_vm_ready')==[1]
    assert read('race_phase')[0]>=1 and read('rcp_track_bank')==[0x1e]
    command('SCREENSHOT '+(R/'default/track7-race-emulator.bmp').as_posix())
    print('PASS actual release: seven labeled previews, matching map banks, wrap both directions, Track 07 flyby/countdown/race')
    print('PASS moving flyby camera with cars/race clock held, no banner, menu music; countdown cue starts after flyby')
