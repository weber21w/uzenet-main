"""Run the exact standalone ELF's UZE, verify SD restoration and collect raw CSV."""
from pathlib import Path
import socket,subprocess,sys,os,time,zlib,struct,shutil,json,threading,argparse
parser=argparse.ArgumentParser();parser.add_argument('--flags',type=int,default=1);parser.add_argument('--trials',type=int,default=1000);parser.add_argument('--output',default='emulator');args=parser.parse_args()
root=Path(__file__).resolve().parent;out=root/'build'/args.output;out.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,'C:/cuzebox-dev-green-led/cuzebox-ex-main/tools');from cuzebox_api import CUzeBoxApi
image=bytearray((root/'SPI_PROBE.UZE').read_bytes());normal=(root/'normal-backup.bin').read_bytes()
image[124416:124416+len(normal)]=normal
plan=bytearray(512);plan[:8]=b'UNSPIP01';plan[8:11]=bytes([args.flags,12,24]);struct.pack_into('<II',plan,12,args.trials,args.trials);struct.pack_into('<I',plan,28,zlib.crc32(plan[:28]));image[186368:186880]=plan
rom=out/'UN_TEST.UZE';rom.write_bytes(image)
(out/'config.cfg').write_text('ResidentBootloader="0"\nSerialRoute="1"\nEspEmulationModel="1"\nStationIp="192.168.0.7"\nBaud="9600"\nSpiRamPagesMode="3"\nSdTimingPreset="3"\n')
lines=bytearray();ready=threading.Event()
def collect():
    with socket.socket() as s:
        s.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1);s.bind(('0.0.0.0',33336));s.listen(1);s.settimeout(90);ready.set()
        c,peer=s.accept()
        with c:
            c.settimeout(90)
            while b'#RESTORED\n' not in lines:
                data=c.recv(4096)
                if not data:break
                lines.extend(data);(out/'raw.csv').write_bytes(lines)
t=threading.Thread(target=collect,daemon=True);t.start();ready.wait(5)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
log=(out/'emulator.log').open('w');exe=Path('C:/cuzebox-dev-green-led/cuzebox-ex-main/cuzebox-at-profile.exe')
p=subprocess.Popen([str(exe),'--headless','--paused','--api-port',str(port),'--config',str((out/'config.cfg').resolve()),str(rom.resolve())],cwd=out,
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=subprocess.STDOUT,creationflags=subprocess.CREATE_NO_WINDOW)
api=CUzeBoxApi(port=port,timeout=10)
try:
    api.wait_ready(20);api.command('EMU_SET frame_limiter 0');api.command('SERIAL_SET ROUTE 1');api.command('RESUME')
    deadline=time.monotonic()+90
    while b'#RESTORED\n' not in lines and time.monotonic()<deadline:time.sleep(.2)
    assert b'#RESTORED\n' in lines,'probe did not finish/restore; inspect CSV and emulator log'
    assert rom.read_bytes()[:61952]==normal,'normal image was not restored exactly'
    rows=[line.split(',') for line in lines.decode().splitlines() if line and not line.startswith('#')]
    controller=[r for r in rows if r[0]=='1'];assert len(controller)==13 and all(int(r[4])==args.trials for r in controller)
    if args.flags==63:
        for phase in ('2','3','4','6'):
            passing=[r for r in rows if r[0]==phase and r[1]=='24']
            assert passing and all(not any(int(v) for v in r[5:9]) for r in passing),(phase,passing)
        passing=[r for r in rows if r[0]=='5' and r[1]=='18' and r[2]=='24']
        assert passing and all(not any(int(v) for v in r[5:9]) for r in passing),passing
        for phase in ('2','3','4','6'):
            failing=[r for r in rows if r[0]==phase and r[1]=='12']
            assert failing and any(int(r[5]) or int(r[6]) for r in failing),(phase,failing)
    (out/'result.json').write_text(json.dumps(dict(scope='functional/cycle-model test, not physical evidence',controller_rows=controller,all_rows=rows,normal_restored=True),indent=2)+'\n')
    print('PASS: standalone headless runner, expected passing/failing probes, exact normal-image SD restoration')
finally:
    try:api.command('QUIT')
    except Exception:pass
    api.close()
    try:p.wait(timeout=5)
    except subprocess.TimeoutExpired:p.terminate();p.wait(timeout=5)
    log.close()
