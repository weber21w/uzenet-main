"""Actual AVR UNOS cartridge through a private TLS Room and Python sidecar."""
from pathlib import Path
import argparse,json,os,socket,subprocess,sys,time

BASE=Path('/mnt/c/uzenet-master/build/unos-gui')
EMU=Path('/mnt/c/cuzebox-dev-green-led/work/unos-release/latest-emu')
SERVER=Path('/mnt/c/uzenet-master')
sys.path.insert(0,str(EMU/'tools'))
from cuzebox_api import CUzeBoxApi
from test_uzenet_room import cert,port

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--root',type=Path,default=Path('/mnt/c/uzenet-master/client-programs/UNOS'))
    parser.add_argument('--frames',type=int,default=2100)
    parser.add_argument('--banks',type=int,default=2)
    parser.add_argument('--emulator',type=Path,default=EMU/'_obj_/unos-validation/cuzebox')
    parser.add_argument('--symbos-runtime',type=Path,required=True)
    parser.add_argument('--symbos-binary',type=Path,required=True)
    args=parser.parse_args()
    work=BASE/('avr-'+str(args.banks)+'banks-'+time.strftime('%Y%m%d-%H%M%S'))
    work.mkdir()
    # Linux-local Unix sockets avoid AF_UNIX path length/DrvFS constraints.
    import tempfile
    runtime=tempfile.TemporaryDirectory(prefix='unos-avr-')
    sock=Path(runtime.name)/'room.sock'
    vms=Path(runtime.name)/'vms';vms.mkdir()
    crt,key=cert(work,'localhost')
    device_crt,device_key=cert(work,'device')
    tcp=port()
    command=['gcc','-std=gnu11','-O2','-pthread',f'-DPORT={tcp}',f'-DUDP_PORT={tcp}',
             '-DUZENET_TEST_IDENTITY_UID=42','-DUZENET_TEST_IDENTITY_PERMISSIONS=2080',
             f'-DCERT_FILE="{crt}"',f'-DKEY_FILE="{key}"',f'-DROOM_SVC_SOCK_PATH="{sock}"',
             f'-DROOM_STATUS_PATH="{work}/room-status.json"',
             str(SERVER/'uzenet-room/uzenet-room-server.c'),str(SERVER/'uzenet-audit/native.c'),
             '-lssl','-lcrypto','-o',str(work/'room')]
    subprocess.run(command,check=True)
    processes=[];logs=[];api=None
    def launch(command,name,cwd=None):
        log=(work/(name+'.log')).open('w');logs.append(log)
        p=subprocess.Popen(list(map(str,command)),cwd=cwd,stdout=log,stderr=log,
                           env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
        processes.append(p);return p
    symbols={}
    for line in subprocess.check_output(['avr-nm','-n',str(args.root/'default/UNOS.elf')],text=True).splitlines():
        parts=line.split()
        if len(parts)==3 and int(parts[0],16)>=0x800000:symbols[parts[2]]=int(parts[0],16)-0x800000
    try:
        launch(['stdbuf','-oL','-eL',work/'room'],'room')
        deadline=time.monotonic()+5
        while not sock.exists():
            assert time.monotonic()<deadline,'Room did not create socket'
            time.sleep(.02)
        launch(['python3',SERVER/'uzenet-unos/server.py','--room-socket',sock,'--symbos-root',vms,
                '--symbos-binary',args.symbos_binary,'--symbos-boot',args.symbos_runtime/'symbosvm.bin',
                '--symbos-image',args.symbos_runtime/'symbosvm.img'],'sidecar')
        values=dict(SerialRoute=1,EspEmulationModel=1,EspAtFirmwareProfile=2,Baud=9600,UartProfile=1,
                    WifiMode=1,WifiName='UnosTest',WifiPass='test',EspAtTranslinkEnabled=1,
                    EspAtTranslinkKind=3,EspAtTranslinkHost='localhost',EspAtTranslinkPort=tcp,
                    SslAuthMode0=3,SslPkiNum0=0,SslCaNum0=0,SslCaPath0=crt,
                    SslPkiCertPath0=device_crt,SslPkiKeyPath0=device_key)
        config=work/'config.cfg'
        pages_mode={2:3,64:8}[args.banks]
        config.write_text('ResidentBootloader=1\nRenderPath=3\nAreaWeightedMode=0\nSpiRamPagesMode='+str(pages_mode)+'\n'+
                          ''.join(f'{k}="{v}"\n' for k,v in values.items()))
        api_port=port()
        launch([args.emulator,'--headless','--unthrottled','--paused',
                '--api-port',api_port,'--config',config,args.root/'default/UNOS.UZE'],'emulator',work)
        api=CUzeBoxApi(port=api_port,timeout=30);api.wait_ready(180)
        api.command('SERIAL_TRACE ON FULL')
        observations=[]
        def read(name,n=1):return api.command(f'READ_MEM SRAM {symbols[name]:#x} {n}')['values']
        for frame in range(0,args.frames,60):
            api.command('RUN_FRAMES 60');api.wait_run_complete(30)
            observation={'frame':frame+60,'state':read('state')[0],'ticks':read('ticks',2),
                         'faults':read('uos_uart_faults')[0],'remote':read('uos_remote',18),
                         'uart':api.command('SERIAL_STATUS'),
                         'ring':read('uos_uart_tx_tail',5),'gpio':api.command('READ_MEM IO 0x20 16')}
            observations.append(observation)
            if len(observations)==1 or observation['state']!=observations[-2]['state']:
                print(json.dumps({key:observation[key] for key in ('frame','state','ticks','faults')}),flush=True)
            if observation['state']==10:
                print('PASS: actual AVR client reached ONLINE through ESP AT, TLS Room and UNOS sidecar',flush=True)
                break
        if observations[-1]['state']==10:
            assert read('uos_memory',15)[14]==args.banks
            import struct
            sys.path.insert(0,str(SERVER/'uzenet-unos'))
            from desktop import PALETTE
            deadline=time.monotonic()+180
            while not list(vms.glob('*/frame.bin')):
                assert time.monotonic()<deadline,'guest capture did not start'
                time.sleep(.1)
            time.sleep(4)
            # Pause between emulator batches to let real server/TLS threads run.
            for _ in range(10):
                api.command('RUN_FRAMES 300');api.wait_run_complete(30);time.sleep(.05)
            data=list(vms.glob('*/frame.bin'))[0].read_bytes()
            pal=struct.unpack_from('<256I',data,20)
            mapping=[]
            for color in pal:
                rgb=((color>>16)&255,(color>>8)&255,color&255)
                mapping.append(min(range(4),key=lambda i:sum((rgb[j]-PALETTE[i][j])**2 for j in range(3))))
            pixels=data[1044:].translate(bytes(mapping))
            fb=bytearray()
            for offset in range(0,9920,128):
                fb.extend(api.command(f'READ_MEM SPIRAM {offset} {min(128,9920-offset)}')['values'])
            unpack=bytes((v>>shift)&3 for v in fb for shift in (6,4,2,0))
            mismatch=[]
            for y in range(160):
                for x in range(248):
                    if 124<=x<132 and 80<=y<90:continue # local cursor save-under
                    if unpack[y*248+x]!=pixels[y*320+x]:mismatch.append((x,y))
            (work/'framebuffer.bin').write_bytes(fb)
            (work/'guest-frame.bin').write_bytes(data)
            (work/'comparison.json').write_text(json.dumps(dict(mismatch=len(mismatch),first=mismatch[:10])))
            assert not mismatch,(len(mismatch),mismatch[:10])
            assert read('uos_uart_faults')[0]==0;assert read('uos_spi_faults')[0]==0
            print('PASS: actual AVR received live SymbOS desktop over UART/TLS/Room; exact viewport, zero faults;',args.banks*64,'KiB',flush=True)
        api.command('SCREENSHOT '+str(work/'screen.bmp'))
        (work/'final-status.json').write_text(json.dumps({'cpu':api.get_state(),
            'esp':api.command('ESP_STATUS'),'regs':api.command('READ_REGS')},indent=2)+'\n')
        (work/'serial-trace.json').write_text(json.dumps(api.command('SERIAL_TRACE READ 0 256'),indent=2)+'\n')
        (work/'observations.json').write_text(json.dumps(observations,indent=2)+'\n')
        print('Evidence:',work,flush=True)
        if observations[-1]['state']!=10:raise AssertionError('actual AVR UNOS did not connect')
    finally:
        if api:api.close()
        for p in reversed(processes):
            p.terminate()
            try:p.wait(timeout=5)
            except subprocess.TimeoutExpired:p.kill();p.wait()
        for log in logs:log.close()
        runtime.cleanup()

if __name__=='__main__':main()
