"""Paired native AVR cartridges with real Room TLS/UDP input delivery.

PUZZLE_PROFILES points to two isolated test profiles (player-1/config.cfg and
player-2/config.cfg). No public service is used by the local launcher.
"""
import json, os, shutil, socket, struct, subprocess, sys, time
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
U=Path(os.environ.get('UZEBOX_ROOT',str(ROOT.parent/'uzebox-master')))
EMU=Path(os.environ.get('CUZEBOX',str(ROOT/'build/puzzle-emulator')))
PROFILES=Path(os.environ['PUZZLE_PROFILES'])
sys.path.insert(0,str(U/'demos/SFA2/tools'))
from emulator_api import Api

def run(*args):return subprocess.check_output(list(map(str,args)),text=True)

for game,rom,source,kind,baud,down,confirm in [
    ('ColumnsUzenet','ColumnsNet','columns_network.c','ColumnsNetworkState',115200,1,8),
    ('Megatris','MegatrisNet','mt_network.c','MT_Network',115200,2,8),
    ('Amoebax','Amoebax','amoebax_network.c','AX_NetworkState',9600,1,256)]:
    if len(sys.argv)>1 and game not in sys.argv[1:]:continue
    R=ROOT/'client-programs'/game;D=R/'default/immediate-live-test';D.mkdir(exist_ok=True)
    (D/'results.json').unlink(missing_ok=True)
    symbols={v[-1]:int(v[0],16) for line in run('avr-nm',R/f'default/{rom}.elf').splitlines() if len(v:=line.split())==3}
    symbols.update({k.split('.lto_priv.')[0]:v for k,v in list(symbols.items()) if '.lto_priv.' in k})
    if game=='Megatris':
        includes='#include "mt_network.c"\n#include "mt_storage.h"\n'
        expr=['offsetof(union MT_Storage,online.transport)','offsetof(union MT_Storage,online.play)',
              'offsetof(MT_Network,phase)','offsetof(MT_Netplay,local_tick)','offsetof(MT_Netplay,remote_tick)','offsetof(MT_Netplay,state)',
              'offsetof(MT_Netplay,stage_count)','offsetof(MT_Network,tx_frame)']
    else:
        includes=f'#include "{source}"\n'
        capture,remote,failed=('captured','tick','failed') if game=='ColumnsUzenet' else ('local_tick','remote_tick','failed')
        expr=['0','0',f'offsetof({kind},phase)']+[f'offsetof({kind},play.{s})' for s in (capture,remote,failed)]
        expr += [f'offsetof({kind},play.'+('sent)' if game=='ColumnsUzenet' else 'stage_count)'),f'offsetof({kind},tx_frame)']
    (D/'layout.c').write_text('#include <stddef.h>\n'+includes+'const unsigned short offsets[]={'+','.join(expr)+'};\n')
    run('avr-gcc','-mmcu=atmega644','-Os','-DAX_NET=1','-DMEGATRIS_NET=1','-DVIDEO_MODE=3','-DRAM_TILES_COUNT=24','-DF_CPU=28636360UL','-fdata-sections',
        '-I'+str(R),'-I'+str(U/'kernel'),'-I'+str(ROOT/'custom-firmware/client'),'-I'+str(ROOT/'custom-firmware/include'),
        '-c',D/'layout.c','-o',D/'layout.o')
    run('avr-objcopy','-O','binary','-j','.rodata.offsets',D/'layout.o',D/'layout.bin')
    no,po,phase,captured,played,failed,queued,transmitted=struct.unpack('<8H',(D/'layout.bin').read_bytes())
    base=symbols['mtStorage'] if game=='Megatris' else symbols['net']
    apis=[];procs=[];logs=[]
    def status():
        def rd(a,off,n=1):return int.from_bytes(a.memory('SRAM',base+off,n),'little')
        return [dict(phase=rd(a,no+phase),captured=rd(a,po+captured,2),played=rd(a,po+played,2),failed=rd(a,po+failed),
                     queued=(rd(a,po+captured,2)-rd(a,po+queued,2)) if game=='ColumnsUzenet' else rd(a,po+queued),
                     transmitted=rd(a,no+transmitted,4)) for a in apis]
    def frames(n):
        for a in apis:a.command('RUN_FRAMES '+str(n))
        for a in apis:a.wait()
    def press(mask):
        for a in apis:a.command(f'SET_INPUT 0 {mask} 4')
        frames(8)
        for a in apis:a.command('CLEAR_INPUT 0')
        frames(4)
    def check():
        states=status()
        if not all(s['phase']==5 and not s['failed'] for s in states):
            print(game,'serial',[a.command('SERIAL_STATUS') for a in apis],flush=True)
            for i,a in enumerate(apis):
                (D/f'failure-{i}.json').write_text(json.dumps(dict(esp=a.command('ESP_STATUS'),uart=a.command('SERIAL_TRACE READ 0 512')),indent=2))
        assert all(s['phase']==5 and not s['failed'] for s in states),(game,states)
        return states
    try:
        for i in range(2):
            d=D/str(i);d.mkdir(exist_ok=True)
            with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
            cfg=f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=0\nFrameRateLimiter=1\nAudioMasterVolume=0\nSerialRoute=1\nEspEmulationModel=1\nBaud="{baud}"\nWifiMode="1"\nWifiName="UzenetTest"\nWifiPass="test"\n'
            cfg+=(PROFILES/f'player-{i+1}/config.cfg').read_text()
            (d/'config.cfg').write_text(cfg)
            cartridge=d/(('AMOEBAX' if game=='Amoebax' else rom)+'.uze')
            shutil.copyfile(R/f'default/{rom}.uze',cartridge)
            log=(d/'emulator.log').open('w');logs.append(log)
            print(game,'starting player',i,flush=True)
            procs.append(subprocess.Popen([str(EMU),'--paused','--config',str(d/'config.cfg'),str(cartridge)],cwd=d,stdout=log,stderr=log,
                env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'}))
            for _ in range(100):
                try:a=Api(port);break
                except OSError:assert procs[-1].poll() is None;time.sleep(.1)
            else:raise RuntimeError('Emulator startup')
            apis.append(a)
            a.command('SERIAL_SET ESP_MODEL 1');a.command('SERIAL_SET AT_FIRMWARE 2');a.command('SERIAL_SET ROUTE 1')
            a.command('SERIAL_SET GAME_OVERRIDE 1')
            title='DoTitle' if game=='ColumnsUzenet' else 'AX_RenderTitle' if game=='Amoebax' else None
            if title:
                a.command('RUN_TO '+str(symbols[title]//2));a.wait()
            # TLS uses wall time. Keep this client running while the second
            # process starts; a debugger pause must not stall its handshake.
            a.command('RESUME')
        deadline=time.monotonic()+30
        while time.monotonic()<deadline:
            esp=[a.command('ESP_STATUS') for a in apis]
            if all(s['user_input_mode']==2 and s['links'][0]['open'] for s in esp):break
            time.sleep(.1)
        else:raise AssertionError((game,'test modules did not establish their configured TLS tunnel',esp))
        for a in apis:a.command('PAUSE')
        print(game,'tunnels',[s['links'][0] for s in esp],flush=True)
        for _ in range(down):press(32)
        begin={'ColumnsUzenet':'ColumnsNetworkBegin','Megatris':'MT_NetworkBegin','Amoebax':'AX_NetworkBegin'}[game]
        for a in apis:
            a.command(f'SET_INPUT 0 {confirm} 10');a.command('RUN_TO '+str(symbols[begin]//2))
        for a in apis:a.wait()
        for a in apis:
            a.command('CLEAR_INPUT 0');a.command('SERIAL_SET ESP_MODEL 1');a.command('SERIAL_SET ROUTE 1')
            a.command('SERIAL_TRACE ON')
        for a in apis:a.command('RESUME')
        deadline=time.monotonic()+30
        while time.monotonic()<deadline:
            time.sleep(.2)
            states=status()
            if all(s['phase']==5 for s in states):break
            if any(s['phase']==0 for s in states):break
        for a in apis:a.command('PAUSE')
        print(game,'connect',status(),flush=True)
        check();frames(300);before=check();frames(120);after=check()
        advances=[b['captured']-a['captured'] for a,b in zip(before,after)]
        expected=60 if game=='ColumnsUzenet' else 120
        assert min(advances)>=expected*0.9,(game,'input throughput',advances,status())
        # RUN_FRAMES pauses a faster emulator until the slower one finishes.
        # Treat that induced skew as bounded congestion, not a latency sample.
        assert all(after[i^1]['captured']-after[i]['played']<64 for i in range(2)),(game,'replay window exhausted',after)
        before=check();apis[0].frames(20);after=check()
        advance=after[0]['captured']-before[0]['captured']
        assert advance>=(8 if game=='ColumnsUzenet' else 16),(game,'paused peer',advance)
        frames(180);final=check()
        assert all(final[i^1]['captured']-final[i]['played']<64 for i in range(2)),(game,'replay window exhausted',final)
        tls_verified=False
        if 'PUZZLE_ROOM_STATUS' in os.environ:
            room=json.loads(Path(os.environ['PUZZLE_ROOM_STATUS']).read_text())
            assert sum(c['tls'] and c['certificate'] for c in room['clients'])==2,(game,'Room TLS client certificates',room)
            (D/'room-status.json').write_text(json.dumps(room,indent=2)+'\n')
            tls_verified=True
        report=dict(passed=True,advances_per_120_fields=advances,paused_peer_local_updates=advance,final=final,hardware_tested=False,tls_client_certificates_verified=tls_verified)
        (D/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(game,report,flush=True)
    finally:
        for a in apis:a.close()
        for p in procs:
            p.terminate()
            try:p.wait(timeout=5)
            except subprocess.TimeoutExpired:p.kill();p.wait()
        for log in logs:log.close()
