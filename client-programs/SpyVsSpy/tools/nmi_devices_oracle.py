"""Exercise native source-device APIs alongside the enclosing NMI oracle.

PPU-side expectations are explicit side-effect contracts, not a timing model.
APU bytes/results come from the pinned compiled primary counter reference.
"""
import struct
from check_audio_bus import read_regions,write_regions
from check_fat import write_memory


def run(emu,symbols,primary,rom):
    s=lambda name:symbols[name]&65535
    def stop(name):emu.command(f"RUN_TO {symbols[name]//2}");emu.wait()
    source=bytes((i*17+23)&255 for i in range(2048))
    video=bytes((i*31+11)&255 for i in range(2340))
    rows=[];abi=set();replays=0
    def request(name,kind,address,value=0,*,oamaddr=0,latch=0,time=8,clock=0,expected_status=0,openbus=0,provider=True):
        nonlocal replays
        primary.reset();primary.sync(clock)
        context=bytearray([0x88,oamaddr,0x37,0xa9,latch,0x35,0x56,0x78])+primary.state()
        original=bytes(context);picture=bytearray(video);result=0
        if expected_status==0:
            primary.sync(time)
            if address==0x4015 and not kind:result=primary.command(2,value=openbus)[1]
            elif 0x4000<=address<=0x4017 and address!=0x4014:
                assert primary.command(1,address,value)[0]==0
            elif not kind:context[4]=0 # Only supported PPU read is the NMI-discarded status.
            elif address==0x2000:context[0]=value
            elif address==0x2001:picture[2080]=value
            elif address==0x2003:context[1]=value
            elif address==0x2005:context[2+latch]=value;context[4]^=1
            elif address==0x4014:
                for i in range(256):picture[2084+((oamaddr+i)&255)]=source[0x200+i]
            else:raise AssertionError((kind,address,value))
            context[8:]=primary.state()
        events=1 if provider else 0
        packet=struct.pack('<IBHB',time,kind,address,value if kind else openbus)+bytes([0x97])*504
        symbol='spy_action_io_write' if kind else 'spy_action_io_read'
        calls=[]
        for repeat in range(2):
            stop('call_run')
            write_regions(emu,[('SPIRAM',0x10000,source),('SPIRAM',0x15000,video),('SPIRAM',0x1b000,packet),
                ('SRAM',s('spy_device_context'),original),('SRAM',s('nmi_io_count'),bytes([0,events])),
                ('SRAM',s('device_request'),struct.pack('<HBB',address,value,kind)),
                ('SRAM',s('call_target'),struct.pack('<H',symbols['test_device_call']//2)+bytes(7))])
            stop(symbol)
            emu.commands(['WRITE_REG R30 173','WRITE_REG R31 82'])
            before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
            for r in (*range(2,18),20,22,23,28,29,30,31):
                assert before['regs'][r]==after['regs'][r],(name,'Device ABI',r)
            assert after['regs'][1]==0 and after['regs'][25]==expected_status,(name,'IO status',after['regs'][25])
            # Failed reads' value is unspecified; no PPU read relies on its value.
            if expected_status==0:assert after['regs'][24]==result,(name,'Read result',after['regs'][24],result)
            stop('call_done')
            values,_=read_regions(emu,[('SRAM',s('call_status'),1),('SRAM',s('spy_device_context'),60),
                ('SPIRAM',0x15000,2340),('SPIRAM',0x10000,2048),('SPIRAM',0x1b000,512),('SRAM',s('nmi_io_count'),1)])
            assert values[0]==bytes([expected_status]),(name,'Call status')
            assert values[1]==context,(name,'Context',[(i,a,b) for i,(a,b) in enumerate(zip(values[1],context)) if a!=b][:12])
            assert values[2]==picture,(name,'Video/OAM')
            assert values[3]==source and values[4]==packet
            assert values[5]==bytes([events]),(name,'Provider event count')
            calls.append(values);abi.add(symbol)
        assert calls[0]==calls[1],(name,'API snapshot replay');replays+=1
        rows.append(name)
        if len(rows)%100==0:print(f'PASS: source device API {len(rows)} ({name})',flush=True)
    for offset in range(256):request(f'dma-offset-{offset}',1,0x4014,2,oamaddr=offset,time=offset+1)
    for address in (0x2000,0x2001,0x2003):
        for value in (0,0x7f,0x80,0xff):request(f'ppu-{address:04x}-{value}',1,address,value)
    for latch in range(2):
        request(f'scroll-latch-{latch}',1,0x2005,0xe3,latch=latch)
        request(f'status-reset-{latch}',0,0x2002,latch=latch)
    for address in (*range(0x4000,0x4014),0x4015,0x4017):
        for value in (0,0x0f,0x80):request(f'apu-{address:04x}-{value}',1,address,value)
    for openbus in (0,0x20,0xff):request(f'apu-status-openbus-{openbus}',0,0x4015,openbus=openbus)
    for kind in range(2):
        for address in (0,0x1fff,0x2002 if kind else 0x2000,0x2004,0x2006,0x2007,0x2008,0x3fff,0x4016,0x4018,0x4100,0x7fff,0x8000,0xffff):
            request(f'unsupported-{kind}-{address:04x}',kind,address,2,expected_status=2,provider=False)
    for page in (0,1,3,0x40,0xff):request(f'unsupported-dma-{page}',1,0x4014,page,expected_status=2,provider=False)
    request('dmc-enable',1,0x4015,0x10,expected_status=2,provider=False)
    for time,clock in ((0,1),(65536,0),(0xffff0000,0)):
        request(f'invalid-time-{time}-{clock}',1,0x2000,0x80,time=time,clock=clock,expected_status=3)
    request('provider-error',1,0x2000,0x80,expected_status=5,provider=False)
    # Reset uses actual native reset routines and must clear reserved PPU bytes too.
    primary.reset();reset_expected=bytes(8)+primary.state()
    stop('call_run');write_regions(emu,[('SRAM',s('spy_device_context'),bytes([0xab])*60),
        ('SRAM',s('call_target'),struct.pack('<H',symbols['spy_device_reset']//2)+bytes(7))])
    stop('spy_device_reset');before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
    for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],('reset ABI',r)
    stop('call_done');assert emu.memory('SRAM',s('spy_device_context'),60)==reset_expected
    assert emu.memory('SRAM',s('call_status'),1)==b'\0';abi.add('spy_device_reset')
    return dict(cases=len(rows)+1,snapshot_replays=replays,oam_dma_offsets=256,api_abi=sorted(abi),results=rows+['reset'])
