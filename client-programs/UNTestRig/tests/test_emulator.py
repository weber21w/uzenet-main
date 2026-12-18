#!/usr/bin/env python3
"""Run the actual AVR ROM and its LAN API in an isolated native CUzeboxEX."""
from pathlib import Path
import argparse,hashlib,http.client,json,os,shutil,socket,subprocess,sys,time,zlib
ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--emulator',type=Path,required=True)
parser.add_argument('--api-tools',type=Path,required=True)
parser.add_argument('--output',type=Path,required=True)
parser.add_argument('--timeout',type=float,default=90)
parser.add_argument('--rom',type=Path,default=ROOT/'default/UN_TEST.UZE')
parser.add_argument('--stack-start',type=lambda x:int(x,0),help='mark free SRAM from this physical data-space address before upload')
parser.add_argument('--upload',action='store_true',help='exercise complete ROM upload and its nested HTTP acknowledgment')
parser.add_argument('--at-profile',action='store_true',help='exercise the actual AVR byte/timestamp capture and binary export')
parser.add_argument('--profile-full',action='store_true')
parser.add_argument('--profile-samples',type=int,default=4)
parser.add_argument('--profile-command',action='append')
parser.add_argument('--profile-echo',type=int,default=0,choices=[0,1])
parser.add_argument('--profile-baud',type=int,default=115200)
parser.add_argument('--profile-sleep',type=int,nargs='+',choices=[0,1,3],default=[0,1])
parser.add_argument('--no-spi',action='store_true',help='exercise short-reply SRAM capture without SPI RAM')
args=parser.parse_args()
sys.path.insert(0,str(args.api_tools));from cuzebox_api import CUzeBoxApi
sys.path.insert(0,str(ROOT/'tools'));from rigctl import RigClient,timing,discover,active_image
args.output.mkdir(parents=True,exist_ok=True)
with socket.socket() as probe: probe.bind(('127.0.0.1',8080))
with socket.socket() as probe: probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
rom=args.output/'UN_TEST.UZE';shutil.copyfile(args.rom,rom)
(args.output/'config.cfg').write_text('ResidentBootloader=0\nSerialRoute="1"\nEspEmulationModel="0"\nStationIp="127.0.0.1"\nSpiRamPagesMode='+('1' if args.no_spi else '3')+'\nSdTimingPreset=3\n',encoding='utf-8')
api=CUzeBoxApi(port=port,timeout=10);client=RigClient('127.0.0.1:8080')
log=(args.output/'emulator.log').open('w')
process=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--api-port',str(port),str(rom.resolve())],cwd=args.output,
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=subprocess.STDOUT,
    creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
evidence={'scope':'functional AVR/API regression; not hardware timing parity',
 'emulator':str(args.emulator.resolve()),
 'emulator_sha256':hashlib.sha256(args.emulator.read_bytes()).hexdigest(),
 'rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest()};success=False
try:
    api.wait_ready(20)
    for cmd in ['EMU_SET resident_bootloader 0','EMU_SET frame_limiter 1','SERIAL_SET ROUTE 1','SERIAL_TRACE ON','RESUME']:
        result=api.command(cmd);assert result.get('ok'),(cmd,result)
    deadline=time.monotonic()+60
    while True:
        try: evidence['startup']=client.request('GET','/v1/status',timeout=2);break
        except (OSError,RuntimeError,ValueError,http.client.HTTPException):
            if time.monotonic()>deadline:
                evidence['esp']=api.command('ESP_STATUS');evidence['cpu']=api.command('GET_DEBUG_INFO')
                evidence['serial']=api.command('SERIAL_TRACE READ')
                ram=b''.join(bytes(api.command(f'READ_MEM SRAM {i} 128')['values']) for i in range(0,4096,128))
                (args.output/'ram.bin').write_bytes(ram)
                api.command('SCREENSHOT '+str((args.output/'failed.png').resolve()))
                raise AssertionError('rig LAN API did not start')
            time.sleep(.5)
    assert evidence['startup'].get('writes_enabled')==1,evidence['startup']
    evidence['discovery']=discover(['127.0.0.1'],timeout=2)
    assert any(r.get('id')==evidence['startup']['id'] for r in evidence['discovery']),evidence['discovery']
    for name in ['at','spi','sd']:
        before=client.request('GET','/v1/status')
        client.request('POST','/v1/tests/'+name,b'')
        result=client.wait(before['run'],args.timeout);evidence[name]=timing(result)
        if name=='spi' and args.no_spi:assert not result['passed'] and result['errors'],result
        else:assert result['passed'] and result['ticks']>0,(name,result)
    assert api.command('SCREENSHOT '+str((args.output/'results.png').resolve())).get('ok')
    if args.at_profile:
        if args.stack_start is not None:
            api.command('PAUSE');sp=api.command('GET_DEBUG_INFO')['sp'];end=min(sp-16,4096)
            for address in range(args.stack_start,end,64):
                count=min(64,end-address)
                assert api.command('WRITE_MEM SRAM '+str(address)+' '+' '.join(['205']*count)).get('ok')
            evidence['stack_canary']={'start':args.stack_start,'initial_sp':sp,'end':end}
            api.command('RESUME')
        capture=args.output/'at-profile'
        with (args.output/'at-profile.log').open('w') as stream:
            subprocess.run([sys.executable,str(ROOT/'tools/at_profile.py'),'127.0.0.1:8080',
                '--output',str(capture),'--samples',str(args.profile_samples),'--echo',str(args.profile_echo),'--baud',str(args.profile_baud),
                '--sleep',*[str(mode) for mode in args.profile_sleep],
                *([x for command in args.profile_command for x in ('--command',command)] if args.profile_command else
                  [] if args.profile_full else ['--command','AT','--command','AT+SLEEP?'])],
                stdout=stream,stderr=subprocess.STDOUT,check=True)
        evidence['at_profile']=json.loads((capture/'results.json').read_text())
        if args.no_spi:
            traces=json.loads((capture/'traces.json').read_text())
            assert all(r['capture_backend']=='avr_workspace' and r['tx_observation_count']==1 for r in traces)
    if args.upload:
        api.command('SERIAL_TRACE CLEAR');api.command('SERIAL_TRACE ON')
        if args.stack_start is not None:
            api.command('PAUSE');sp=api.command('GET_DEBUG_INFO')['sp'];end=min(sp-16,4096)
            assert args.stack_start<end,(args.stack_start,sp)
            for address in range(args.stack_start,end,64):
                count=min(64,end-address)
                assert api.command('WRITE_MEM SRAM '+str(address)+' '+' '.join(['205']*count)).get('ok')
            evidence['stack_canary']={'start':args.stack_start,'initial_sp':sp,'end':end}
            api.command('RESUME')
        image=active_image(rom)
        # The emulator's finite passive TCP queue drops the request prefix
        # if a whole ROM is sent at once. Pace this fixture so it exercises
        # the AVR upload/ACK stack independently of that emulator limitation.
        connection=http.client.HTTPConnection('127.0.0.1',8080,timeout=120)
        connection.putrequest('POST','/v1/update',skip_accept_encoding=True)
        connection.putheader('Content-Length',str(len(image)))
        connection.putheader('X-Image-CRC32',f'{zlib.crc32(image):08x}')
        connection.endheaders()
        for offset in range(0,len(image),256):
            connection.send(image[offset:offset+256]);time.sleep(.15)
        response=connection.getresponse();payload=response.read();connection.close()
        evidence['upload']=json.loads(payload);evidence['upload_fixture_paced']=True
        assert response.status==202,(response.status,payload)
        assert evidence['upload'].get('message')=='verified; installing and rebooting',evidence['upload']
        time.sleep(3)
        assert api.command('SCREENSHOT '+str((args.output/'installed.png').resolve())).get('ok')
    success=True;print('PASS: actual AVR LAN API/discovery, UART/SD and '+('expected missing-SPI result' if args.no_spi else 'SPI')+'; restored video/communications (functional checks only)')
finally:
    if not success:
        try:
            api.command('SERIAL_TRACE EXPORT COOKED');evidence['cpu']=api.command('GET_DEBUG_INFO');evidence['serial']=api.command('SERIAL_TRACE READ');evidence['esp']=api.command('ESP_STATUS')
            ram=b''.join(bytes(api.command(f'READ_MEM SRAM {i} 128')['values']) for i in range(0,4096,128))
            (args.output/'ram.bin').write_bytes(ram)
        except Exception as error: evidence['diagnostic_error']=str(error)
    if 'stack_canary' in evidence:
        try:
            api.command('PAUSE');mark=evidence['stack_canary'];data=[]
            for address in range(mark['start'],mark['end'],64):
                data+=api.command(f"READ_MEM SRAM {address} {min(64,mark['end']-address)}")['values']
            untouched=0
            for byte in data:
                if byte!=205:break
                untouched+=1
            mark['untouched_bytes_above_globals']=untouched
        except Exception as error:evidence['stack_canary_error']=str(error)
    (args.output/'results.json').write_text(json.dumps(evidence,indent=2)+'\n',encoding='utf-8')
    try: api.command('QUIT')
    except Exception: pass
    api.close()
    try: process.wait(timeout=5)
    except subprocess.TimeoutExpired: process.terminate();process.wait(timeout=5)
    log.close()
