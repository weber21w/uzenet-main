"""Two real AVR ROMs with real v4 endpoints and an in-process peer link.

Uses SFA2's existing private UART/stack-probe emulator. No server or device
is contacted. UART byte timing and two hardware RX slots are emulated.
"""
import ctypes as C,json,os,shutil,socket,struct,subprocess,sys,time
from pathlib import Path
R=Path(__file__).resolve().parents[1]
U=Path(os.environ.get('UZEBOX_ROOT',str(R.parents[2]/'uzebox-master')))
S=U/'demos/SFA2';F=R.parents[1]/'custom-firmware'
if not F.exists(): F=Path('/mnt/c/uzenet-master/custom-firmware')
D=R/'default/network-test';D.mkdir(exist_ok=True)
sys.path.insert(0,str(S/'tools'))
from emulator_api import Api
def run(*args): return subprocess.check_output(list(map(str,args)),cwd=R,text=True)
# Extend a private copy of the timing fixture to cover ordinary AT mode:
# TXC marks the final stop bit, and PA7 flow applies only after binary entry.
emulator=D/'emulator'
source=S/'build/network-stack/emulator'
emulator.mkdir(exist_ok=True)
for path in source.iterdir():
    if path.is_dir() and path.name!='_obj_':
        shutil.copytree(path,emulator/path.name,dirs_exist_ok=True)
for path in source.iterdir():
    if path.is_file() and (path.suffix in ('.c','.h','.mk','.inc') or path.name=='Makefile'):
        shutil.copy2(path,emulator/path.name)
avr=(source/'cu_avr.c').read_text()
avr=avr.replace('static unsigned np_active,','static unsigned np_controlled;\nstatic unsigned np_active,')
avr=avr.replace('np_active=1;np_ack=', 'np_controlled=0;np_active=1;np_ack=')
avr=avr.replace('if(op==1){np_ack=value;', 'if(op==1){np_controlled=1;np_ack=value;')
avr=avr.replace('(!ready&&!np_tail)', '(np_controlled&&!ready&&!np_tail)')
avr=avr.replace('(ready||np_tail)', '(!np_controlled||ready||np_tail)')
avr=avr.replace('if(!ready)np_tail--;','if(!ready&&np_tail)np_tail--;')
avr=avr.replace('>=0?32U:0U)', '>=0?96U:0U)')
(emulator/'cu_avr.c').write_text(avr)
run('make','-C',emulator,'TSYS=linux','-j2')
symbols={v[-1]:int(v[0],16) for line in run('avr-nm',R/'default/Amoebax.elf').splitlines() if len(v:=line.split())==3}
fields=['network.phase','serial.phase','play.local_tick','play.remote_tick','play.failed','play.stopped','play.final_sent','play.remote_final']
board=['cells','clear_rows','clear_row_bits','resolve_rows','resolve_row_bits','gravity_columns','pair',
       'pair_index','pending_garbage','phase','phase_timer','chain_step','clear_colored_count','gravity_landing','lost','score','rng']
expr=['offsetof(AX_NetworkState,'+x.removeprefix('network.')+')' for x in fields]
expr+=['offsetof(AX_Board,'+x+')' for x in board]+['sizeof(AX_Board)','offsetof(AX_Board,pair.active)']
(D/'layout.c').write_text('#include <stddef.h>\n#include "amoebax_network.c"\nconst unsigned short ax_probe[]={'+','.join(expr)+'};\n')
run('avr-gcc','-mmcu=atmega644','-Os','-DAX_NET=1','-DVIDEO_MODE=3','-DRAM_TILES_COUNT=24','-DF_CPU=28636360UL','-fdata-sections',
    '-I'+str(R),'-I'+str(U/'kernel'),'-I'+str(F/'client'),'-I'+str(F/'include'),'-c',D/'layout.c','-o',D/'layout.o')
run('avr-objcopy','-O','binary','-j','.rodata.ax_probe',D/'layout.o',D/'layout.bin')
layout=dict(zip(fields+board+['board_size','pair_active'],struct.unpack('<'+'H'*len(expr),(D/'layout.bin').read_bytes())))
fixture=(S/'tools/network_peer_fixture.c').read_text().replace('cfg[18]!=0x82','cfg[18]!=4').replace('history,3,1<<active,2','history,3,1<<active,4')
fixture=fixture.replace('uint8_t pads[8]={0};memcpy(pads+2*j,v->pads+2*j,2);','uint8_t pads[UR_PAD_MAX]={0};memcpy(pads+4*j,v->pads+4*j,4);')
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
apis=[];procs=[];logs=[];entered=[False,False];ack=[0,0];loaded=[False,False];dropped=False;stopped=False;now=0
at_step=[0,0];at_buf=[bytearray(),bytearray()];at_replies=[[],[]]
at_commands=[b'+++',b'AT\r\n',b'AT+UART_CUR=57600,8,1,0,0\r\n',b'AT\r\n',b'AT+CIPSEND\r\n']
def mem(i,offset,size=1): return apis[i].memory('SRAM',symbols['net']+layout[offset],size)
def value(i,key): return int.from_bytes(mem(i,key,2 if key in ('play.local_tick','play.remote_tick') else 1),'little')
def write(i,address,data): apis[i].command('WRITE_MEM SRAM '+str(address&4095)+' '+' '.join(map(str,data)))
def probe(i,extra=''):
    p=apis[i].command('NET_PROBE '+extra);assert not p['overrun'],(i,p)
    for b in p['tx']:
        if at_step[i]<len(at_commands):
            # Exercise the ROM bootstrap at its actual USART divider. The AT
            # facade is modeled; binary commands use the real ESP endpoint.
            divider=int.from_bytes(apis[i].memory('IO',0xc4,2),'little')
            assert divider==(372 if at_step[i]<3 else 61),(i,at_step[i],divider)
            at_buf[i].append(b);expected=at_commands[at_step[i]]
            assert expected.startswith(at_buf[i]),(i,bytes(at_buf[i]))
            if bytes(at_buf[i])==expected:
                if at_step[i] in (1,3): at_replies[i].extend(b'\r\nOK\r\n')
                elif at_step[i]==4: at_replies[i].extend(b'\r\nOK\r\n>')
                at_step[i]+=1;at_buf[i].clear()
        else: lib.fixture_byte(i,b,now)
    return p
try:
    for i in range(2):
        directory=D/str(i);directory.mkdir(exist_ok=True);rom=directory/'Amoebax.uze';shutil.copy2(R/'default/Amoebax.uze',rom)
        with socket.socket() as sock: sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
        (directory/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\n')
        log=(directory/'emulator.log').open('w');logs.append(log)
        p=subprocess.Popen([str(emulator/'cuzebox'),str(rom)],cwd=directory,
            env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'},stdout=log,stderr=log);procs.append(p)
        for _ in range(150):
            try: a=Api(port,False);break
            except OSError: assert p.poll() is None;time.sleep(.1)
        else: raise RuntimeError('emulator startup')
        apis.append(a);a.command('LOAD_ROM WAIT '+str(rom))
        a.command(f'RUN_TO {symbols["AX_RenderTitle"]//2}');a.wait()
        a.command('SET_INPUT 0 32 2');a.frames(2);a.command('SET_INPUT 0 0 1');a.frames(1)
        a.command('SET_INPUT 0 256 10');a.command(f'RUN_TO {symbols["AX_NetworkBegin"]//2}');a.wait()
        probe(i,'ON');a.command('STACK_PROBE CLEAR');a.command(f'BREAK SET {symbols["AX_NetworkLoaded"]//2}')
        a.command('STEP_INTO');a.wait();a.command('SET_INPUT 0 0 1')
    for field in range(5000):
        now+=17
        for i,a in enumerate(apis):
            keys=(64 if (field//35+i)%2 else 128)|(256 if field%47==0 else 0)|32
            a.command(f'SET_INPUT 0 {keys} 1');a.frames(1)
            if a.command('READ_REGS')['pc']==symbols['AX_NetworkLoaded']//2 and not loaded[i]:
                # Identical seeded clears generate real attacks on both owners.
                for p in range(2):
                    base=symbols['ax_match']+p*layout['board_size']
                    write(i,base+14*6,[1]*4)
                    for name,data in [('clear_rows',[0]*14+[15]),('clear_row_bits',[0,64]),
                                      ('phase',[1]),('phase_timer',[1]),('chain_step',[1]),('clear_colored_count',[4]),('pair_active',[0])]:
                        write(i,base+layout[name],data)
                loaded[i]=True;a.command('BREAK CLEAR ALL');a.command('STEP_INTO');a.wait()
            probe(i)
            if at_replies[i]:
                reply=at_replies[i];at_replies[i]=[]
                probe(i,'RX '+' '.join(map(str,reply)))
            if value(i,'serial.phase')==3 and not ack[i]: probe(i,'ACK 1');ack[i]=field+3
            if ack[i] and field>=ack[i] and not entered[i]:
                probe(i,'ACK 0');probe(i,'RX '+' '.join(map(str,record(0x80,[85,78,4,2,255,1,0,7,6,40]))));entered[i]=True
            assert value(i,'network.phase')!=6 and not value(i,'play.failed'),(i,field,value(i,'network.phase'),value(i,'serial.phase'))
        lib.fixture_poll(now)
        for i in range(2):
            data=[]
            while (b:=lib.fixture_take(i))>=0: data.append(b)
            if data:
                if i==0 and value(0,'play.local_tick')>40 and not dropped: dropped=True
                else: probe(i,'RX '+' '.join(map(str,data)))
        ticks=[value(i,'play.local_tick') for i in range(2)]
        stopped=all(value(i,'play.final_sent') and value(i,'play.remote_final') for i in range(2))
        if field%100==0: print('AVR fields',field,'ticks',ticks,'phase',[value(i,'network.phase') for i in range(2)],flush=True)
        if stopped: break
    assert stopped and dropped and all(loaded) and at_step==[5,5]
    assert all(value(i,'play.remote_final') for i in range(2))
    # Match states after draining the delayed streams (ignore render caches).
    sizes=[90,15,2,15,2,1,12,2,2,1,1,1,1,1,1,4,2]
    for p in range(2):
        for name,size in zip(board,sizes):
            address=symbols['ax_match']+p*layout['board_size']+layout[name]
            assert apis[0].memory('SRAM',address,size)==apis[1].memory('SRAM',address,size),(p,name)
    stacks=[a.command('STACK_PROBE') for a in apis]
    gaps=[s['minimum_sp']+1-(symbols['__bss_end']&65535) for s in stacks]
    assert min(gaps)>0,gaps
    report=dict(passed=True,local_ticks=ticks,final_verified=stopped,
        lost_reply_recovered=dropped,uart_overruns=0,stack_gap=gaps,boot_baud=9600,baud=57600,at_bootstrap=True,hardware_tested=False,
        backend='two actual AVR ROMs / real ESP endpoint / in-process peer delivery')
    (D/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
finally:
    for a in apis: a.close()
    for p in procs:
        p.terminate()
        try:p.wait(timeout=5)
        except subprocess.TimeoutExpired:p.kill();p.wait()
    for log in logs:log.close()
