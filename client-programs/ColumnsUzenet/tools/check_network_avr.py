"""Two actual ROMs, real v4 endpoints, timed UART and PA7 emulator fixture.
No public server, credentials or physical device is used.
"""
import ctypes as C
import json, os, shutil, socket, struct, subprocess, sys, time
from pathlib import Path
R=Path(__file__).resolve().parents[1]
U=Path(os.environ.get('UZEBOX_ROOT',str(R.parents[2]/'uzebox-master')))
F=R.parents[1]/'custom-firmware'
S=U/'demos/SFA2'
D=R/'default/network-test';D.mkdir(exist_ok=True)
sys.path.insert(0,str(S/'tools'))
from emulator_api import Api
def run(*args): return subprocess.check_output(list(map(str,args)),cwd=R,text=True)
emulator=Path(os.environ.get('COLUMNS_EMULATOR',str(S/'build/network-stack/emulator/cuzebox')))
if not emulator.exists(): raise RuntimeError('Build SFA2 tools/check_network_stack.py fixture first')
symbols={v[-1]:int(v[0],16) for line in run('avr-nm',R/'default/ColumnsNet.elf').splitlines() if len(v:=line.split())==3}
fields=['phase','serial.phase','play.tick','play.captured','play.received','play.sent','play.failed','op','serial.pending','serial.tag']
(D/'layout.c').write_text('#include <stddef.h>\n#include "columns_network.c"\nconst unsigned short offsets[]={'+','.join('offsetof(ColumnsNetworkState,'+s+')' for s in fields)+'};\n')
run('avr-gcc','-mmcu=atmega644','-Os','-DVIDEO_MODE=3','-DRAM_TILES_COUNT=34','-DF_CPU=28636360UL','-fdata-sections',
    '-I'+str(R),'-I'+str(U/'kernel'),'-I'+str(F/'client'),'-I'+str(F/'include'),'-c',D/'layout.c','-o',D/'layout.o')
run('avr-objcopy','-O','binary','-j','.rodata.offsets',D/'layout.o',D/'layout.bin')
offsets=dict(zip(fields,struct.unpack('<'+'H'*len(fields),(D/'layout.bin').read_bytes())))
fixture=(S/'tools/network_peer_fixture.c').read_text().replace('cfg[18]!=0x82','cfg[18]!=2').replace('history,3,1<<active,2','history,3,1<<active,2')
fixture=fixture.replace('if(uo_next(client+i,now,packet,dst)){', 'if((now%300u)<(i?220u:180u) && uo_next(client+i,now,packet,dst)){')
fixture=fixture.replace('uint8_t pads[8]={0};memcpy(pads+2*j,v->pads+2*j,2);','uint8_t pads[UR_PAD_MAX]={0};memcpy(pads+2*j,v->pads+2*j,2);')
(D/'peer.c').write_text(fixture)
run('cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared','-I'+str(F/'include'),
    *[F/'src'/('un_'+n+'.c') for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')],
    F/'tests/relay_crypto.c',D/'peer.c','-lcrypto','-o',D/'peer.so')
lib=C.CDLL(str(D/'peer.so'));lib.fixture_reset()
def record(kind,payload):
    data=bytes([kind])+bytes(payload);crc=0
    for b in data:
        crc^=b
        for _ in range(8): crc=((crc<<1)^(7 if crc&128 else 0))&255
    return bytes([126])+b''.join(bytes([125,b^32]) if b in (125,126) else bytes([b]) for b in data+bytes([crc]))+bytes([126])
apis=[];procs=[];logs=[];ack=[0,0];entered=[False,False];now=0;dropped=False
seen=[[{},{}],[{},{}]];compared=set();initialized=[False,False];max_ahead=0;curse_seen=False;garbage_seen=False;final_seen=False
sizes={'well':192,'preview':6,'piece':6,'piecex':2,'piecey':2,'piecerot':2,'droptimer':2,
 'state':2,'statetimer':2,'stateframe':2,'lfsr':6,'crashcomingup':2,'crashcomingdown':2,
 'cursetype':2,'cursetime':4,'sideheld':2,'halfstep':2,'wasmagicjewel':2,'magicjewelssummoned':2,
 'chain':2,'score':2,'crashheight':2,'jewels':4,'wellfullness':4,'flashingjeweltimer':2,
 'magicjewelsonscreen':1,'game_state':1,'level':1,'winner':1,'cursorpos':1,'padstate':4,'oldpadstate':4}
for name in ('magicjewelsonscreen','game_state','level','winner','cursorpos'): del sizes[name]
sizes['lfsr']=4
def width(key): return 2 if key.startswith('play.') and key!='play.failed' else 1
net_bytes=max(offsets[key]+width(key) for key in fields)
net_views=[bytes(),bytes()]
def read_net(i): net_views[i]=apis[i].memory('SRAM',symbols['net'],net_bytes)
def value(i,key): return int.from_bytes(net_views[i][offsets[key]:offsets[key]+width(key)],'little')
def probe(i,extra=''):
    p=apis[i].command('NET_PROBE '+extra)
    assert not p['overrun'],(i,p)
    for b in p['tx']:lib.fixture_byte(i,b,now)
    return p
try:
    for i in range(2):
        directory=D/str(i);directory.mkdir(exist_ok=True);rom=directory/'COLUNET.UZE';shutil.copy2(R/'default/ColumnsNet.uze',rom)
        with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
        # Exercise the installed application directly. The resident SD browser
        # can select a previous cartridge using persistent bootloader EEPROM.
        (directory/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nResidentBootloader=0\n')
        log=(directory/'emulator.log').open('w');logs.append(log)
        p=subprocess.Popen([str(emulator),'--headless','--paused','--config',str(directory/'config.cfg'),
                            '--api-port',str(port),str(rom)],cwd=directory,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'},stdout=log,stderr=log);procs.append(p)
        for _ in range(150):
            try:a=Api(port,False);break
            except OSError:assert p.poll() is None;time.sleep(.1)
        else:raise RuntimeError('Emulator startup failed')
        apis.append(a);a.command('LOAD_ROM WAIT '+str(rom));a.command(f'RUN_TO {symbols["DoTitle"]//2}');a.wait()
        assert a.memory('SRAM',symbols['music_flags'],1)[0]&1, 'Music SD/SPI load failed'
        a.frames(45);a.screenshot(directory/'title.png')
        a.command('SET_INPUT 0 32 2');a.frames(2);a.command('SET_INPUT 0 0 2');a.frames(2)
        a.command('SET_INPUT 0 8 10');a.command(f'RUN_TO {symbols["ColumnsNetworkBegin"]//2}');a.wait()
        probe(i,'ON');a.command('STACK_PROBE CLEAR');a.command('STEP_INTO');a.wait();a.command('SET_INPUT 0 0 1')
        a.command(f'BREAK SET {symbols["DoPlay"]//2}')
    for field in range(3000):
        now+=17
        for i,a in enumerate(apis):
            # Start ready screens, then rotate, move, drop and attack.
            keys=(64 if (field//35+i)%2 else 128)|32
            if field%29==0:keys|=2
            if field%61==0:keys|=1
            if field in (150,151,600,601,1100,1101):keys|=8
            a.command(f'SET_INPUT 0 {keys} 1');a.frames(1);read_net(i)
            if (a.command('READ_REGS')['pc']&0x7fff)==symbols['DoPlay']//2:
                if not initialized[i]:
                    # Same authored starting board on both replicas: scoring
                    # creates real curse attacks, and score funds garbage.
                    for p in range(2):
                        for name,data in [('state',[32]),('score',[30]),('flashingjeweltimer',[1])]:
                            a.command(f'WRITE_MEM SRAM {(symbols[name]+p)&65535} '+' '.join(map(str,data)))
                        a.command(f'WRITE_MEM SRAM {(symbols["well"]+96*p+90)&65535} 1 1 1')
                    initialized[i]=True
                # One paused SRAM snapshot avoids hundreds of debugger round
                # trips per comparison, while checking every original field.
                ram=a.memory('SRAM',0,4096)
                def at(name,offset=0,size=1):
                    address=(symbols[name]+offset)&4095
                    return ram[address:address+size]
                for owner in range(2):
                    tick=value(i,'play.captured' if owner==i else 'play.tick')
                    if tick and tick not in seen[i][owner]:
                        snap={name:at(name,size//2*owner,size//2).hex() for name,size in sizes.items()}
                        # Result presentation is shared after both final records;
                        # it is not part of either well's simulation timeline.
                        seen[i][owner][tick]=snap
                        if tick in seen[i^1][owner]:
                            for name in snap:
                                if name=='state' and '10' in (snap[name],seen[i^1][owner][tick][name]):continue
                                assert snap[name]==seen[i^1][owner][tick][name],(field,owner,tick,name,snap[name],seen[i^1][owner][tick][name])
                            compared.add((owner,tick))
                    curse_seen |= bool(at('cursetype',owner)[0]&63)
                    garbage_seen |= bool(at('crashheight',owner)[0])
                max_ahead=max(max_ahead,(value(i,'play.captured')-value(i,'play.tick'))&65535 if value(i,'play.captured')>=value(i,'play.tick') else 0)
                final_seen |= at('network_done')[0]==3
                a.command('BREAK CLEAR ALL');a.command('STEP_INTO');a.wait();a.command(f'BREAK SET {symbols["DoPlay"]//2}')
                read_net(i)
            probe(i)
            if value(i,'serial.phase')==3 and not ack[i]:probe(i,'ACK 1');ack[i]=field+3
            if ack[i] and field>=ack[i] and not entered[i]:
                probe(i,'ACK 0');probe(i,'RX '+' '.join(map(str,record(0x80,[85,78,4,2,255,1,0,7,6,40]))));entered[i]=True
            assert value(i,'phase')!=6 and not value(i,'play.failed'),(i,field,{k:value(i,k) for k in fields})
        lib.fixture_poll(now)
        for i in range(2):
            data=[]
            while (b:=lib.fixture_take(i))>=0:data.append(b)
            if data:
                if i==0 and value(0,'play.tick')>40 and not dropped:dropped=True
                else:probe(i,'RX '+' '.join(map(str,data)))
        if field%100==0:print('AVR fields',field,'ticks',[value(i,'play.tick') for i in range(2)],'compared',len(compared),'phase',[[value(i,k) for k in ('phase','serial.phase','op','serial.pending','serial.tag')] for i in range(2)],'fixture',[lib.fixture_state(i) for i in range(2)],flush=True)
        if field==500:
            for i,a in enumerate(apis):a.screenshot(D/str(i)/'game.png')
        if len(compared)>=800 and final_seen:break
    assert dropped and len(compared)>=800 and max_ahead>=4 and curse_seen and garbage_seen and final_seen,(len(compared),max_ahead,curse_seen,garbage_seen,final_seen)
    assert all(a.memory('SRAM',symbols['network_done'],1)[0]==3 for a in apis)
    assert apis[0].memory('SRAM',symbols['winner'],1)==apis[1].memory('SRAM',symbols['winner'],1)
    assert all(a.memory('SRAM',symbols['songStalls'],2)==bytes(2) for a in apis), 'Music underrun during network play'
    stacks=[a.command('STACK_PROBE') for a in apis]
    gaps=[s['minimum_sp']+1-(symbols['__bss_end']&65535) for s in stacks]
    assert min(gaps)>0,gaps
    report=dict(passed=True,compared_game_ticks=len(compared),lost_reply_recovered=dropped,uart_overruns=0,stack_gap=gaps,baud=115200,at_commands=False,hardware_tested=False,music_underruns=0,local_moveahead_ticks=max_ahead,curse_applied=curse_seen,garbage_applied=garbage_seen,final_handshake=final_seen)
    (D/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
except Exception as error:
    diagnostics=[]
    for a in apis:
        try:diagnostics.append(dict(cpu=a.command('READ_REGS'),state=a.command('GET_STATE'),
                                    rom=a.command('GET_ROM_INFO'),run=a.command('RUN_STATUS')))
        except Exception:pass
    (D/'failure.json').write_text(json.dumps(dict(error=repr(error),diagnostics=diagnostics),indent=2)+'\n')
    raise
finally:
    for a in apis:a.close()
    for p in procs:
        p.terminate()
        try:p.wait(timeout=5)
        except subprocess.TimeoutExpired:p.kill();p.wait()
    for log in logs:log.close()


