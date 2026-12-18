#!/usr/bin/env python3
"""Control a UNTestRig on the LAN; uses only the Python standard library."""
from __future__ import annotations
import argparse,datetime,getpass,hashlib,http.client,json,os,socket,struct,sys,time,zlib
from pathlib import Path
from urllib.parse import urlsplit
ACTIVE=61952
TOTAL=2*ACTIVE+512+4*1024*1024+512
def discover(broadcasts=None,timeout=2):
    nonce=os.urandom(8).hex();request=('UNTESTRIG? '+nonce).encode('ascii');found={}
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock:
        # The measured ESP sends UDP discovery replies to its configured remote
        # port 33333, even when the broadcast query used an ephemeral port.
        sock.setsockopt(socket.SOL_SOCKET,socket.SO_BROADCAST,1);sock.bind(('',33333));sock.settimeout(.15)
        deadline=time.monotonic()+timeout;next_send=0
        while time.monotonic()<deadline:
            if time.monotonic()>=next_send:
                for target in broadcasts or ['255.255.255.255']:
                    try: sock.sendto(request,(target,33333))
                    except OSError: pass
                next_send=time.monotonic()+.4
            try: data,peer=sock.recvfrom(513)
            except socket.timeout: continue
            try: record=json.loads(data)
            except (ValueError,UnicodeError): continue
            if len(data)>512 or record.get('rig')!='UNTestRig' or record.get('nonce')!=nonce or record.get('api')!=1 or record.get('port')!=8080: continue
            record=dict(record);record.pop('nonce',None);record['url']=f'http://{peer[0]}:8080'
            found[(record.get('id',''),peer[0])]=record
    return list(found.values())
class RigClient:
    def __init__(self,url):
        if '://' not in url: url='http://'+url
        self.url=url.rstrip('/');self.endpoint=urlsplit(self.url);self.identity=None;self.next_request=0.0
        if self.endpoint.scheme!='http' or not self.endpoint.hostname or self.endpoint.path not in ('','/') or self.endpoint.username:
            raise ValueError('use a LAN URL such as http://192.168.1.50:8080')
    def request(self,method,path,body=None,headers=None,timeout=8):
        # Give the AVR time to finish its AT+CIPCLOSE before the ESP reuses
        # that link ID. This host pacing is outside measured AVR test time.
        delay=self.next_request-time.monotonic()
        if delay>0: time.sleep(delay)
        connection=http.client.HTTPConnection(self.endpoint.hostname,self.endpoint.port or 8080,timeout=timeout)
        try:
            connection.request(method,path,body=body,headers=headers or {})
            reply=connection.getresponse();payload=reply.read(4097)
            if len(payload)>4096: raise RuntimeError('API response exceeds limit')
            result=json.loads(payload)
            if reply.status>=400: raise RuntimeError(f'HTTP {reply.status}: {result.get("message","request rejected")}')
            if result.get('id'): self.identity=result['id']
            return result
        finally:
            connection.close()
            self.next_request=time.monotonic()+0.1
    def wait(self,before,timeout):
        deadline=time.monotonic()+timeout;last='waiting for API';next_discovery=time.monotonic()+5
        while time.monotonic()<deadline:
            time.sleep(.5)
            try:
                result=self.request('GET','/v1/results',timeout=4)
                if result['run']>before and not result['running']: return result
            except (OSError,http.client.HTTPException,ValueError) as error:
                last=type(error).__name__
                if self.identity and time.monotonic()>=next_discovery:
                    for record in discover(timeout=1):
                        if record.get('id')==self.identity: self.url=record['url'];self.endpoint=urlsplit(self.url);break
                    next_discovery=time.monotonic()+5
        raise TimeoutError(f'API did not report completion ({last}); check the local display')
def active_image(path):
    data=path.read_bytes()
    if len(data)!=TOTAL or data[:8]!=b'UZEBOX\x01\0': raise ValueError('expected the complete fixed-size UN_TEST.UZE')
    n=struct.unpack_from('<I',data,8)[0]
    if not 0<n<=61440 or zlib.crc32(data[512:512+n])!=struct.unpack_from('<I',data,0x14e)[0]: raise ValueError('invalid AVR program CRC/size')
    if struct.unpack_from('<I',data,0x195)[0]!=TOTAL-ACTIVE or b'UZROMID1UNTEST00' not in data[512:512+n]: raise ValueError('wrong target/layout')
    return data[:ACTIVE]
def timing(result):
    divisor=result.get('divisor',0);cpu=result.get('cpu_hz',0)
    if not divisor or not cpu: return result
    result=dict(result)
    result['seconds']=result['ticks']*divisor/cpu
    result['tick_us']=divisor*1_000_000/cpu
    if result.get('timer')=='vsync':
        result['timing_resolution_us']=1_000_000/60
        result['timing_note']='Frame-clock reliability test; not microsecond round-trip measurement'
    if result['samples'] and result['test'] in (1,7,9,10,11,12,13):
        result['min_us']=result['min_ticks']*divisor*1_000_000/cpu
        result['max_us']=result['max_ticks']*divisor*1_000_000/cpu
        result['mean_us']=result.get('sample_ticks',0)*divisor/cpu*1_000_000/result['samples'] if result.get('sample_ticks') else result['seconds']*1_000_000/result['samples']
    elif result['seconds']: result['bytes_per_second']=result['bytes']/result['seconds']
    return result
def decode_diagnostics(record):
    raw=bytes.fromhex(record['hex'])
    if record.get('version')!=1 or len(raw) not in (96,120,168,192) or record.get('mask',0)&15!=15:
        raise ValueError('incomplete or unsupported firmware diagnostics')
    pages=[struct.unpack_from('<6I',raw,24*i) for i in range(4)]
    boot,uart,timing,wifi=pages
    radio=raw[72:76]
    result=dict(raw=record,build_id=f'{boot[0]:08x}',reset_reason=boot[1],retained_boot_count=boot[2],
        previous_fault=f'{boot[3]:08x}',previous_build_id=f'{boot[4]:08x}',uptime_ms=boot[5],
        uart=dict(zip(('crc_errors','malformed_frames','fifo_overflows','framing_errors','parity_errors','buffer_full_events'),uart)),
        timing=dict(zip(('max_pa7_pause_us','max_service_gap_us','max_service_work_us','service_calls','total_pa7_pause_us','baud'),timing)),
        wifi=dict(rssi_dbm=struct.unpack('b',radio[:1])[0] if radio[3]&1 else None,
            channel=radio[1] if radio[3]&1 else None,power_save=radio[2] if radio[3]&2 else None,
            event_observer=bool(radio[3]&4),disconnects=wifi[1],connections=wifi[2],last_disconnect_reason=wifi[3],
            free_heap=wifi[4],minimum_free_heap=wifi[5]))

    if len(raw)>=120 and record['mask']&16:
        f=struct.unpack_from('<4I2H2B',raw,96)
        result['faults']=dict(zip(('current_seed','packets_seen','selected_packets','delay_queue_full','every','delay_ms','mask','pending'),f))
    if record['mask']&96:
        if len(raw) not in (168,192) or record['mask']&96!=96:
            raise ValueError('incomplete service profile pages')
        values=struct.unpack_from('<12I',raw,120)
        result['service_profile']=dict(zip(('max_uart_us','max_boot_us','max_receive_us','max_schedule_us',
            'max_endpoint_us','max_lock_wait_us','max_recv_call_us','max_send_call_us','max_mac_us',
            'max_flush_us','min_active_heap8_bytes','active_samples'),values))
        if not values[11]:result['service_profile']['min_active_heap8_bytes']=None
    if record['mask']&128:
        if len(raw)!=192:
            raise ValueError('incomplete extended diagnostic page')
        values=struct.unpack_from('<5I',raw,172)
        if raw[168:172]==b'STK1':
            allocated,free,flags,reserved1,reserved2=values
            if not 0<allocated<=65536 or free>allocated or flags&~1 or reserved1 or reserved2:
                raise ValueError('invalid worker stack diagnostic page')
            result['worker_stack']=dict(allocated_bytes=allocated,minimum_free_bytes=free,
                heap_free_mac=bool(flags&1),
                note='On-demand lifetime SDK stack-fill watermark; no per-packet scan. Measures exercised paths only.')
        elif raw[168:172]==b'MAC1':
            attempts,quiet,old,new,errors=values
            if not 0<=quiet<=attempts<=4096 or (not quiet and (old or new)):
                raise ValueError('invalid MAC benchmark counters')
            result['mac_bench']=dict(attempts=attempts,uninterrupted_pairs=quiet,
                reference_total_us=old,candidate_total_us=new,errors=errors,
                reference_mean_us=old/quiet if quiet else None,candidate_mean_us=new/quiet if quiet else None,
                note='Paired alternating order; excludes task-switch samples. ISR time remains included. Original wire tag retained.')
        else:raise ValueError('unknown extended diagnostic page')
    return result

def main():
    if len(sys.argv)>1 and sys.argv[1]=='discover':
        parser=argparse.ArgumentParser(description='Find UNTestRig devices by UDP broadcast')
        parser.add_argument('--broadcast',action='append');parser.add_argument('--timeout',type=float,default=2)
        args=parser.parse_args(sys.argv[2:]);print(json.dumps(discover(args.broadcast,args.timeout),indent=2));return
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('host');parser.add_argument('--output',type=Path)
    sub=parser.add_subparsers(dest='command',required=True)
    sub.add_parser('status')
    sub.add_parser('diagnostics')
    faults=sub.add_parser('faults',help='configure a private test firmware only; mask 1=drop,2=duplicate,4=corrupt,8=delay')
    faults.add_argument('--seed',type=int,default=1);faults.add_argument('--every',type=int,default=0)
    faults.add_argument('--mask',type=int,default=0);faults.add_argument('--delay-ms',type=int,default=0)
    test=sub.add_parser('test');test.add_argument('name',choices=('at','spi','sd','uart','uart223722','uart230400','uartbuffered','uartbuffered223722','uartbuffered230400','endpoint223722','flow223722','game223722','gamepush223722'));test.add_argument('--timeout',type=float,default=60)
    update=sub.add_parser('update');update.add_argument('rom',type=Path)
    flash=sub.add_parser('flash');flash.add_argument('firmware',type=Path)
    flash.add_argument('--offset',type=lambda value:int(value,0),default=0)
    flash.add_argument('--ssid',help='hold replacement Wi-Fi credentials in volatile SPI RAM before flashing')
    flash.add_argument('--open-network',action='store_true')
    flash.add_argument('--return-host',help='new LAN address if the firmware rejoins a different network')
    flash.add_argument('--timeout',type=float,default=3600)
    sub.add_parser('retry-flash')
    sub.add_parser('discard-flash')
    args=parser.parse_args()
    if args.host=='auto':
        records=discover()
        if len(records)!=1: parser.error(f'discovery found {len(records)} rigs; specify a host explicitly')
        args.host=records[0]['url']
    client=RigClient(args.host)
    record={'host':client.url,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'command':args.command}
    began=time.perf_counter_ns()
    before=client.request('GET','/v1/status')
    if args.command=='status': result=before
    elif args.command=='diagnostics':
        client.request('POST','/v1/tests/diagnostics',b'')
        status=client.wait(before['run'],30)
        if not status['passed']: raise RuntimeError('firmware diagnostics unavailable; requires the updated custom firmware')
        result=decode_diagnostics(client.request('GET','/v1/diagnostics'))
    elif args.command=='faults':
        if not (0<=args.seed<=0x7fffffff and 0<=args.every<=65535 and 0<=args.mask<=15 and 0<=args.delay_ms<=2000):
            parser.error('fault settings outside documented bounds')
        record['fault_settings']=dict(seed=args.seed,every=args.every,mask=args.mask,delay_ms=args.delay_ms)
        settings=struct.pack('<IHBH',args.seed,args.every,args.mask,args.delay_ms)
        client.request('POST','/v1/faults',settings)
        result=client.wait(before['run'],30)
        if not result['passed']: raise RuntimeError('fault configuration rejected; requires a private fault-injection firmware build')
    elif args.command=='test':
        if args.name.startswith('uart'):
            target=230400 if args.name.endswith('230400') else 223722 if args.name.endswith('223722') else 115200
            divisor=round(28636363/(8*target))
            actual=28636363/(8*divisor)
            record['uart_config']={'esp_requested_baud':target,'avr_ubrr':divisor-1,'avr_actual_baud':actual,
                'avr_error_percent':100*(actual/target-1),'echo_frames_requested':1024,'receive_method':'scanline-buffered IRQ-on' if 'buffered' in args.name else 'polled IRQ-off; not scanline-buffered'}
        if args.name in ('game223722','gamepush223722'):
            record['uart_config']=dict(esp_requested_baud=223722,game_frames_requested=18000 if before['build'] in (2823,2826,2828,2830,2832,2834,2836) else 600,push=args.name=='gamepush223722',receive_method='HSYNC RX with ISR PA7 pause',transmit_method='HSYNC TX queue')
        if args.name=='flow223722':
            record['uart_config']={'esp_requested_baud':223722,'echoes_requested':128,'payload_bytes':24,'logical_capacity':31,'pause_at':4,'receive_method':'HSYNC RX with ISR PA7 pause','transmit_method':'HSYNC TX queue'}
        if args.name=='endpoint223722':
            record['uart_config']=dict(esp_requested_baud=223722,transactions_requested=1024,deliberate_retries=64,receive_method='scanline-buffered IRQ-on',transmit_method='HSYNC TX queue',operations=['SERVICE_INFO','NET_STATUS'])
        client.request('POST','/v1/tests/'+args.name,b'')
        result=client.wait(before['run'],args.timeout)
    elif args.command=='update':
        image=active_image(args.rom);record['rom_sha256']=hashlib.sha256(args.rom.read_bytes()).hexdigest()
        result=client.request('POST','/v1/update',image,{'Content-Type':'application/octet-stream','X-Image-CRC32':f'{zlib.crc32(image):08x}'},timeout=300)
        result['note']='API may disappear while the AVR installs/reboots; reconnect with status'
    elif args.command=='flash':
        image=args.firmware.read_bytes();span=(len(image)+4095)&~4095
        if not image or len(image)>4*1024*1024 or args.offset<0 or args.offset%4096 or args.offset+span>4*1024*1024:
            parser.error('firmware must fit the 4 MiB slot at a nonnegative 4 KiB-aligned flash offset')
        if args.ssid is not None:
            ssid=args.ssid.encode('ascii');password=b'' if args.open_network else getpass.getpass('Wi-Fi password (session only): ').encode('ascii')
            if not 1<=len(ssid)<=32 or len(password)>64 or (password and len(password)<8): parser.error('invalid SSID/password length')
            client.request('POST','/v1/wifi',bytes([len(ssid),len(password)])+ssid+password)
            del password
        record.update(firmware_sha256=hashlib.sha256(image).hexdigest(),firmware_bytes=len(image),flash_offset=args.offset)
        print('Uploading and verifying firmware; LAN will pause during the flash job.',file=sys.stderr,flush=True)
        client.request('POST','/v1/firmware',image,{'Content-Type':'application/octet-stream','X-Image-CRC32':f'{zlib.crc32(image):08x}','X-Flash-Offset':str(args.offset)},timeout=args.timeout)
        print('Firmware accepted. Waiting for the rig to bring the LAN API back.',file=sys.stderr,flush=True)
        if args.return_host: client=RigClient(args.return_host)
        result=client.wait(before['run'],args.timeout)
    elif args.command=='retry-flash':
        client.request('POST','/v1/firmware/retry',b'');result=client.wait(before['run'],3600)
    else: result=client.request('POST','/v1/firmware/discard',b'')
    record['wall_seconds']=(time.perf_counter_ns()-began)/1_000_000_000
    record['result']=timing(result)
    encoded=json.dumps(record,indent=2)+'\n'
    if args.output: args.output.write_text(encoded,encoding='utf-8')
    print(encoded,end='')
    if result.get('run') and not result.get('running') and result.get('passed')==0: raise SystemExit(1)
if __name__=='__main__':
    try: main()
    except (ValueError,OSError,RuntimeError,http.client.HTTPException) as error: raise SystemExit(str(error))
