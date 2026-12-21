"""Verify concurrent SPI effects and release back to continuing music."""
import json
from test_scanout import symbols
def check(api,out,minimum_events=21,linked_symbols=None):
    s=linked_symbols if linked_symbols is not None else symbols('combat')
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v,offset=0):api.command(f'WRITE_MEM SRAM {s[n]+offset} '+' '.join(map(str,v)))
    assert read('sfx_started',2)>=minimum_events, 'Menu/gameplay events did not request effects'
    # This switch exists only in the optional diagnostic arena. Production
    # gameplay never used it; its unreferenced storage is now collected.
    if 'combat_pause' in s:write('combat_pause',[1])
    api.frames(90)
    assert read('GbAudioOverrideMask')==0
    before=read('music_vsyncs',2);fx_before=read('sfx_frames',2)
    entries=json.loads((out/'sfx.json').read_text())
    packed=(out/'SFX.DAT').read_bytes()
    write('sfx_ready',[0])
    for name in ('VALIDATE','HURT','SWORD'):
        e=next(e for e in entries if e['name']==name);ch=e['channel']
        offset=e['offset']
        if ch==1:
            write('sfx_buffer',packed[offset:offset+16],8);offset+=16
        write('sfx_id',[entries.index(e)],ch)
        write('sfx_position',offset.to_bytes(2,'little'),ch*2)
        write('sfx_left',[e['frames']],ch)
    api.frames(2)
    assert read('GbAudioOverrideMask')==13
    assert read('sfx_frames',2)>=fx_before+3
    samples=[]
    for _ in range(6):api.frames(1);samples.append(read('GbLastSample'))
    assert len(set(samples))>1,'Mixer output is constant'
    api.frames(60)
    assert read('GbAudioOverrideMask')==0,'Effects did not release music channels'
    # A finite fanfare can legitimately resume a different track, resetting
    # its source-frame counter. The Vsync service and underrun counter persist.
    assert (read('music_vsyncs',2)-before)&65535>60,'Music stopped during effects'
    assert not read('music_underruns',2),'Music starved during effects'
    assert not read('live_error') and not read('live_missed')
    if 'combat_pause' in s:write('combat_pause',[0])
    result=dict(passed=True,events_started=read('sfx_started',2),concurrent_channels=3,music_continued=True,channels_released=True,samples=samples)
    (out/'sfx-results.json').write_text(json.dumps(result,indent=2));return result
