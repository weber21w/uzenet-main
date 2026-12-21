"""CUEX online-render stress fixture with debugger-injected lockstep grants.

Runs the unmodified ROM's network branch, prediction, gameplay, audio and draw
code. The injected grants replace the remote endpoint: this is a frame-budget
test, not verification of UART, relay delivery or canonical peer agreement.
"""
import argparse, hashlib, json, os, re, shutil, socket, struct, subprocess, time
from pathlib import Path
from spi_emulator_api import Api

ROOT=Path(__file__).resolve().parents[1]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('emulator',type=Path)
    p.add_argument('--out',type=Path,default=ROOT/'build/vs-online-render')
    p.add_argument('--fields',type=int,default=2000)
    p.add_argument('--seat',type=int,choices=(0,1),default=0)
    a=p.parse_args();out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
    symbols={}
    for line in (ROOT/'default/spi/MoleMania.sym').read_text().splitlines():
        v=line.split()
        if len(v)==3:symbols[re.sub(r'\.lto_priv\.\d+$','',v[2])]=int(v[0],16)&65535
    # Compile offsets instead of assuming host alignment or stale AVR layout.
    names=['serial.phase','serial.pending','serial.length','serial.since','sent_at',
           'phase','seat','seed','have_pad','pads','preview','preview_count','preview_prefix','preview_latched']
    src=out/'layout.c';obj=out/'layout.o';binary=out/'layout.bin'
    src.write_text('#include <stddef.h>\n#include "net/mole_network.c"\n'
        'const unsigned short probe_layout[]={'+','.join('offsetof(__typeof__(net),'+n+')' for n in names)+',sizeof(net)};\n')
    def cp(path):
        path=path.resolve()
        return '/mnt/'+path.drive[0].lower()+path.as_posix()[2:] if os.name=='nt' else str(path)
    prefix=['wsl','-e'] if os.name=='nt' else []
    subprocess.run(prefix+['avr-gcc','-mmcu=atmega644','-Os','-DVIDEO_MODE=0','-DRAM_TILES_COUNT=1','-DMAX_SPRITES=0',
        '-DVIDEO_MODE_PATH='+cp(ROOT/'spi_video/mode'),'-DF_CPU=28636360UL','-fdata-sections','-I'+cp(ROOT),
        '-I'+cp(ROOT.parents[1]/'kernel'),'-c',cp(src),'-o',cp(obj)],check=True)
    subprocess.run(prefix+['avr-objcopy','-O','binary','-j','.rodata.probe_layout',cp(obj),cp(binary)],check=True)
    offsets=dict(zip(names+['size'],struct.unpack('<'+'H'*(len(names)+1),binary.read_bytes())))
    from vs_layout import layout
    vsfields=layout(out)
    rom=out/'MOLEMANI.UZE';shutil.copy2(ROOT/'default/spi/MOLEMANI.UZE',rom)
    report={'passed':False,'rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),
        'scope':__doc__,'seat':a.seat,'samples':[]}
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (out/'config.cfg').write_text('ApiServer=0\nSpiRamPagesMode=3\nFrameRateLimiter=0\n')
    exe=a.emulator.resolve();api=None
    with (out/'emulator.log').open('w') as log:
        proc=subprocess.Popen([str(exe),'--headless','--paused','--api-port',str(port)],cwd=out,
            stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='invalid',SDL_AUDIODRIVER='invalid'),
            creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
        try:
            deadline=time.monotonic()+20
            while time.monotonic()<deadline:
                try:api=Api(port);break
                except OSError:time.sleep(.05)
            assert api
            def wait():
                deadline=time.monotonic()+90
                while time.monotonic()<deadline:
                    if api.command('RUN_STATUS')['paused']:return
                    time.sleep(.001)
                raise TimeoutError('run control')
            def run_to(name):
                api.command(f'RUN_TO {symbols[name]//2}');wait()
                return api.command('READ_REGS')['cycle']
            def write_at(address,data):
                api.command(f'WRITE_MEM SRAM {address&4095} '+' '.join(map(str,data)))
            def read(name,size=1):return int.from_bytes(api.memory('SRAM',symbols[name]&4095,size),'little')
            def vsread(name):
                offset,size=vsfields[name]
                return int.from_bytes(api.memory('SRAM',(symbols['vs']+offset)&4095,size),'little')
            api.command('LOAD_ROM WAIT '+rom.as_posix());run_to('mole_prepare_begin')
            write_at(symbols['screen'],[5,0]);write_at(symbols['vs_started'],[0])
            # Three neutral grants precede the three-frame delayed local queue.
            queue=[(0,0)]*3;tick=0;worst=0
            for field in range(a.fields):
                phase=vsread('phase');confirmed=field%2==0
                if phase!=3:
                    controls=(256,256) if (field//12)%2 else (0,0)
                else:
                    directions=(16,128,32,64)
                    controls=tuple(directions[((tick//48)+seat)%4] |
                        (256 if tick%139 in range(12,28) else 0) |
                        (1 if tick%211 in range(72,90) else 0) for seat in range(2))
                grant=queue.pop(0) if confirmed else (0,0)
                if confirmed:queue.append(controls);tick+=phase==3
                net=bytearray(offsets['size'])
                net[offsets['serial.phase']]=6;net[offsets['serial.pending']]=1
                net[offsets['phase']]=4;net[offsets['seat']]=a.seat
                net[offsets['have_pad']]=int(confirmed)
                struct.pack_into('<I',net,offsets['seed'],0x12345678)
                # Pending exchange prevents endpoint traffic in this isolated fixture.
                now=(read('vsync_counter',2)*17)&65535
                for name in ('serial.since','sent_at'):struct.pack_into('<H',net,offsets[name],now)
                struct.pack_into('<HH',net,offsets['pads'],*grant)
                pending=([grant]+queue) if confirmed else queue
                net[offsets['preview_count']]=len(pending)
                for i,pads in enumerate(pending):struct.pack_into('<H',net,offsets['preview']+i*2,pads[a.seat])
                net[offsets['preview_latched']]=1
                write_at(symbols['net'],net)
                api.command(f'SET_INPUT 0 {controls[a.seat]} 1000000')
                begin=api.command('READ_REGS')['cycle']
                end=run_to('mole_prepare_end');cycles=(end-begin)&0xffffffff
                status={'field':field,'frame':vsread('frame'),'phase':vsread('phase'),'cycles':cycles,
                    'missed':read('live_missed'),'error':read('live_error'),'stack':read('live_stack_free')}
                status['network_phase']=api.memory('SRAM',(symbols['net']+offsets['phase'])&4095,1)[0]
                assert status['network_phase']==4,status
                if status['phase']==3:
                    worst=max(worst,cycles)
                    if field%100==0:print(status,flush=True)
                    report['samples'].append(status)
                    if status['missed'] or status['error']:
                        report['failure_state']=list(api.memory('SRAM',symbols['vs']&4095,129))
                        raise AssertionError(status)
                run_to('mole_prepare_begin')
            assert len(report['samples'])>100,'Fixture did not exercise online gameplay'
            report.update(passed=True,worst_play_cycles=worst,fields=a.fields)
        finally:
            (out/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
            if api:api.close()
            if proc.poll() is None:proc.terminate()
            proc.wait(timeout=10)
if __name__=='__main__':main()
