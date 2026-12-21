import json
from test_scanout import symbols
from export_music import decode
from test_music import expected

def check(api,out):
    sym=symbols('music')
    def read(name,size=1):return int.from_bytes(api.memory('SRAM',sym[name]&4095,size),'little')
    for _ in range(30):
        if read('music_ready'):break
        assert not read('music_error'),read('music_error');api.frames(30)
    assert read('music_ready') and not read('music_error'),read('music_error')
    data=(out/'MUSIC.GBR').read_bytes()
    assert api.memory('SPIRAM',0,len(data))==data,'SD -> SPI copy differs'
    frames,loop=decode(data)
    snapshots=[]
    api.command('AUDIO_SCOPE ENABLE')
    api.command('AUDIO_DEBUG ENABLE')
    for advance in (1,60,600):
        api.frames(advance)
        index=read('GbStreamFrameIndex',4);loops=read('GbStreamLoops',4)
        ticks=index if not loops else len(frames)+(loops-1)*(len(frames)-loop)+index-loop
        got=(index,read('GbStreamWrites',4),read('GbStreamWriteHash',2),loops)
        assert got==expected(frames,loop,ticks),(got,expected(frames,loop,ticks))
        assert not read('music_error')
        snapshots.append(dict(ticks=ticks,index=index,writes=got[1],hash=got[2],loops=loops,
                              sample=read('GbLastSample'),active=read('active'),
                              pulses=api.memory('SRAM',sym['GbPulses']&4095,12).hex(),
                              registers=api.memory('SRAM',sym['GbRegisters']&4095,48).hex()))
    api.command('AUDIO_DEBUG CLEAR');api.frames(1)
    debug=api.command('AUDIO_DEBUG READ')
    values=[e['value'] for e in debug['events']]
    assert values and min(values)<max(values), 'PWM output did not vary'
    assert min(values)>0 and max(values)<255, 'PWM clipped'
    crossing=None
    if len(data)>65536:
        offsets=[];offset=32
        for f in frames:offsets.append(offset);offset+=1+len(f)*2
        index=next(i for i in range(len(frames)-1) if offsets[i]<=65535<offsets[i+1])
        def write(name,value,size):
            api.command('WRITE_MEM SRAM '+str(sym[name]&4095)+' '+' '.join(str(v) for v in value.to_bytes(size,'little')))
        write('position',offsets[index],4);write('GbStreamFrameIndex',index,4)
        write('GbStreamWrites',0,4);write('GbStreamWriteHash',0,2);write('GbStreamLoops',0,4)
        api.frames(3);end=read('GbStreamFrameIndex',4)
        assert end>index and not read('music_error')
        checksum=0;writes=0
        for f in frames[index:end]:
            for a,v in f:writes+=1;checksum=((checksum*33+a)*33+v)&65535
        assert (read('GbStreamWrites',4),read('GbStreamWriteHash',2))==(writes,checksum)
        crossing=dict(start_offset=offsets[index],start_frame=index,end_frame=end,writes=writes,hash=checksum)
    return dict(spi_bytes_verified=len(data),snapshots=snapshots,bank_crossing=crossing,
                pwm=dict(samples=len(values),minimum=min(values),maximum=max(values)))
