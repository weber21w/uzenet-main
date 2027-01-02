#!/usr/bin/env python3
"""Capture real, complete emulator frames and verify coprocessor health."""
import argparse, hashlib, json, os, struct, sys, socket, subprocess, tempfile, time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--rom',type=Path,default=ROOT/'default/Qbert.uze')
parser.add_argument('--elf',type=Path,default=ROOT/'default/Qbert.elf')
parser.add_argument('--output',type=Path,default=ROOT/'verification/local')
args=parser.parse_args()
EMU=Path(os.environ.get('CUZEBOX_ROOT',str(ROOT/'build/emulator-current')))
sys.path.insert(0,str(EMU/'tools'))
from cuzebox_api import CUzeboxEXApi
out=args.output.resolve()
out.mkdir(parents=True,exist_ok=True)
config=out/'config.cfg'
config.write_text('ResidentBootloader=0\nRenderPath=3\nEspAtFirmwareProfile="2"\nSpiRamPagesMode=3\nSerialRoute="1"\nEspEmulationModel="1"\nBaud="9600"\nUartProfile="1"\n')
symbols={}
for line in subprocess.check_output(['avr-nm','-S','--radix=d',str(args.elf.resolve())],text=True).splitlines():
    parts=line.split()
    if len(parts)==4:symbols[parts[3]]=(int(parts[0])&0xffff,int(parts[1]))
with tempfile.TemporaryDirectory() as folder:
    binary=Path(folder)/'rom.bin'
    subprocess.check_call(['avr-objcopy','-O','binary','-R','.eeprom',str(args.elf.resolve()),str(binary)])
    probe=struct.unpack_from('<10H',binary.read_bytes(),symbols['qbert_hash_layout'][0])
with socket.socket() as s:
    s.bind(('127.0.0.1',0));port=s.getsockname()[1]
log=(out/'emulator.log').open('w')
proc=subprocess.Popen([str(EMU/'cuzebox'),'--headless','--paused','--data-dir',str(out/'runtime'),
    '--config',str(config),'--api-port',str(port),str(args.rom.resolve())],
    cwd=out,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
api=CUzeboxEXApi(port=port,timeout=30)
report={}
try:
    api.wait_ready(20)
    api.command('DIAGNOSTICS ENABLE');api.command('DIAGNOSTICS MASK 5')
    api.command('STACK_PROBE ON')
    api.command('SCANLINE_PROFILE ENABLE')
    api.command('SCREENSHOT_SETTINGS PRESET WIDTH256')
    api.command('SCREENSHOT_SETTINGS SET X_WIDTH 576')
    api.command('SCREENSHOT_SETTINGS SET Y_SCALE 2')
    def read(name,n=1):
        values=[]
        for off in range(0,n,256):
            count=min(256,n-off)
            chunk=api.command(f'READ_MEM SRAM {symbols[name][0]+off} {count}')['values']
            assert len(chunk)==count
            values.extend(chunk)
        return values
    def frames(n):
        assert api.command(f'RUN_FRAMES {n}').get('ok')
        api.wait_run_complete(60)
        assert read('qbert_cp_error')==[0],read('qbert_cp_error')
    marker=symbols['QbertFramePresented'][0]//2
    def complete():
        api.command(f'BREAK SET {marker}');api.command('RESUME')
        deadline=time.monotonic()+15
        while not api.get_state()['paused']:
            if time.monotonic()>deadline:raise AssertionError('Presentation timeout')
            time.sleep(.01)
        api.command('BREAK CLEAR ALL')
        api.command('STEP_INTO')
        assert read('qbert_cp_error')==[0]
    def capture(name,players=False):
        complete()
        if players and read('draw_flicker')[0]:complete()
        # A swap occurs in blanking. Let the beam scan its new front bank;
        # drawing the following frame only touches the separate back bank.
        frames(2)
        assert api.command('SCREENSHOT '+str(out/name)).get('ok')
    frames(200);api.command(f'WRITE_MEM SRAM {symbols["qbert_scanout_late"][0]} 0');api.command(f'WRITE_MEM SRAM {symbols["qbert_spi_window_overrun"][0]} 0');capture('menu.png')
    if 'NativeRasterCommand' in symbols:
        # The experimental renderer can take longer than a short test press.
        api.command('SET_INPUT 0 8 900')
        for _ in range(30):
            frames(30)
            if read('qbert',1)!=[0]:break
        api.command('CLEAR_INPUT 0')
    else:
        api.command('SET_INPUT 0 8 30');frames(40);api.command('CLEAR_INPUT 0')
    for _ in range(80):
        frames(30)
        header=read('qbert',4)
        if header[:2]==[3,0] and int.from_bytes(bytes(header[2:4]),'little')>=35:break
    else:raise AssertionError(('Local game did not reach play',read('qbert',4)))
    complete()
    # Wait for the reveal wipe, then drive both real pads during spawn
    # protection. Count simulation ticks independently of rendered frames.
    def simulation_frame():
        # Session counters can reset after a wipe; this stays monotonic.
        address=symbols['qbert'][0]+probe[9]
        return int.from_bytes(bytes(api.command(f'READ_MEM SRAM {address} 4')['values']),'little')
    count=simulation_frame()
    report['before_inputs']=read('qbert',symbols['qbert'][1])
    assert report['before_inputs'][probe[8]:probe[8]+6]==[0]*6,'Second pad reads held while idle'
    def until(target):
        for _ in range(72):
            header=read('qbert',4)
            assert header[:2]==[3,0],header
            if simulation_frame()>=target:return
            frames(6)
        raise AssertionError('Local movement timeout')
    api.command('SET_INPUT 0 128 900');api.command('SET_INPUT 1 32 900')
    until(count+16);api.command('CLEAR_INPUT 0');api.command('CLEAR_INPUT 1')
    report['after_inputs']=read('qbert',symbols['qbert'][1])
    assert report['after_inputs'][probe[7]:probe[7]+6]==[0,0,0,1,0,0]
    assert report['after_inputs'][probe[8]:probe[8]+6]==[0,1,0,0,0,0]
    until(count+30);capture('local-coop.png',players=True)
    report['after_release']=read('qbert',symbols['qbert'][1])
    assert report['after_release'][probe[7]:probe[7]+6]==[0]*6
    assert report['after_release'][probe[8]:probe[8]+6]==[0]*6
    report['independent_controllers_verified']=True
    report['spi_window_overrun']=read('qbert_spi_window_overrun')[0]
    assert not report['spi_window_overrun'],report['spi_window_overrun']
    report['scanout_deadline_missed']=read('qbert_scanout_late')[0]
    assert not report['scanout_deadline_missed'],report['scanout_deadline_missed']
    report['known_black_scanout_rows']=0 if 'NativeRasterCommand' in symbols else sum(bool(v&8) for v in read('g_row_status',128))
    # Ask the running AVR to compare the actual front SPI bank with a fresh
    # complete firmware readback. Only the diagnostic request flag is edited.
    api.command(f'WRITE_MEM SRAM {symbols["qbert_verify_request"][0]} 1')
    api.command(f'BREAK SET {marker}');api.command('RESUME')
    deadline=time.monotonic()+20
    while not api.get_state()['paused']:
        if time.monotonic()>deadline:raise AssertionError('Verification entry timeout')
        time.sleep(.01)
    before_verify=read('qbert',symbols['qbert'][1])
    api.command('BREAK CLEAR ALL');api.command('STEP_INTO')
    api.command(f'BREAK SET {symbols["QbertFrameVerified"][0]//2}');api.command('RESUME')
    deadline=time.monotonic()+60
    while not api.get_state()['paused']:
        if time.monotonic()>deadline:raise AssertionError('Front bank verification timeout')
        time.sleep(.01)
    assert read('qbert',symbols['qbert'][1])==before_verify
    report['front_bank_verification']={
        'error':read('qbert_verify_error')[0],
        'bytes_compared':int.from_bytes(bytes(read('qbert_verify_bytes',2)),'little'),
        'canonical_state_unchanged':True,
    }
    assert report['front_bank_verification']['error']==0,report['front_bank_verification']
    assert report['front_bank_verification']['bytes_compared']==8192,report['front_bank_verification']
    api.command('BREAK CLEAR ALL')
    report['coprocessor']=dict(ready=read('qbert_cp_ready')[0],error=read('qbert_cp_error')[0])
    report['diagnostics']=api.command('DIAGNOSTICS STATUS')
    assert report['diagnostics']['events']==0,report['diagnostics']
    assert report['coprocessor']==dict(ready=1,error=0),report['coprocessor']
    report['game_header']=read('qbert',16)
    report['stack']=api.command('STACK_PROBE STATUS')
    scan=[]
    for start in range(40,241,50):
        scan.extend(api.command(f'SCANLINE_PROFILE ROWS {start} {min(50,241-start)}')['rows'])
    report['scanline_timing']={
        'rows_checked':len(scan),
        'minimum_cycles':min(row['line_cycles'] for row in scan),
        'maximum_cycles':max(row['line_cycles'] for row in scan),
    }
    bad=[row for row in scan if not row['valid'] or row['line_cycles']!=1820]
    assert not bad,bad
    report['serial']=api.command('SERIAL_STATUS')
    report['rom_sha256']=hashlib.sha256(args.rom.read_bytes()).hexdigest()
    report['package']=json.loads((ROOT/'verification/package.json').read_text()) if args.rom.resolve()==ROOT/'default/Qbert.uze' else {'sha256':report['rom_sha256'],'runtime_files':[args.rom.name]}
    report['renderer']='AVR tile/sprite band compositor' if 'NativeRasterCommand' in symbols else 'ESP graphics coprocessor'
    report.update(result='PASS',screenshots=['menu.png','local-coop.png'])
    (out/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    print('PASS',out,flush=True)
finally:
    api.close();proc.terminate();proc.wait(timeout=10);log.close()
