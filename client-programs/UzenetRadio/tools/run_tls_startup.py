#!/usr/bin/env python3
"""Supervised six-boot read-only ESP TLS survey, with original AVR restore."""
import argparse,hashlib,importlib.util,json,os,signal,subprocess,sys,time
from pathlib import Path
import numpy as np
ROOT=Path(__file__).resolve().parents[1]

def decode(path,hw):
    spec=importlib.util.spec_from_file_location('tls_uart',hw/'at-probe/analyze.py');uart=importlib.util.module_from_spec(spec);spec.loader.exec_module(uart)
    raw=np.fromfile(path,dtype=np.uint8);streams=[];faults=[]
    for bit in (0,1):
        f,e=uart.frames((raw&(1<<bit))!=0,2000000,9600,error_times=True,center_edges=True);streams.append(f);faults.append(e)
    return raw,streams,faults

def analyze(path,hw,expected_build=None):
    import re
    raw,(tx,rx),faults=decode(path,hw);tb=bytes(x['byte'] for x in tx);rb=bytes(x['byte'] for x in rx)
    cycles=[]
    for cycle in range(1,7):
        marker=bytes([0xe7,ord('T'),ord('S'),cycle,0xa5^cycle]);i=tb.find(marker)
        if i<0:raise ValueError(f'Missing cycle marker {cycle}')
        start=tx[i]['start_s'];j=tb.find(b'AT+UNSSL?\r\n',i+5)
        next_marker=bytes([0xe7,ord('T'),ord('S'),cycle+1,0xa5^(cycle+1)])
        boundary=tb.find(next_marker,i+5) if cycle<6 else tb.find(bytes([0xe7])+b'TSDONE',i+5)
        if j<0 or boundary<0 or j>=boundary:raise ValueError(f'Missing TLS query in cycle {cycle}')
        end_j=tb.find(b'AT+SYSRAM?\r\n',j)
        if end_j<0 or end_j>=boundary:raise ValueError('Missing post-query boundary')
        lo,hi=tx[j]['start_s'],tx[end_j]['start_s']
        chosen=[x for x in rx if lo<=x['start_s']<hi];data=bytes(x['byte'] for x in chosen)
        match=re.search(rb'\+UNSSL:([0-9,-]+)\r\n',data)
        if not match or b'\r\nOK\r\n' not in data:raise ValueError(f'Incomplete TLS reply {cycle}')
        values=list(map(int,match[1].split(b',')));assert len(values)==9
        fields=['ip_ms','start_ms','dns_ms','tcp_ms','done_ms','attempts','failures','stage','result'];row=dict(zip(fields,values));row.update(cycle=cycle,reset_marker_s=start,query_s=lo)
        row['failure_records']=[list(map(int,m.split(b','))) for m in re.findall(rb'\+UNSSLERR:([0-9,-]+)\r\n',data)]
        nd=re.search(rb'\+UNSSLND:(\d+),(\d+),(\d+)',data)
        if nd:row['tls_nodelay']=list(map(int,nd.groups()))
        policy=re.search(rb'\+UNNET:([0-9,-]+)\r\n',data)
        if policy:row['network_policy']=list(map(int,policy[1].split(b',')))
        row['wifi_events']=[list(map(int,m.split(b','))) for m in re.findall(rb'\+UNWIFI:([0-9,-]+)\r\n',data)]
        row['tls_steps']=[list(map(int,m.split(b','))) for m in re.findall(rb'\+UNSSLSTEP:([0-9,-]+)\r\n',data)]
        trace=re.search(rb'\+UNTRACE:(\d+),(\d+)',data)
        if trace:row['trace_counts']=list(map(int,trace.groups()))
        diag_bytes=bytes(x['byte'] for x in rx if hi<=x['start_s']<tx[boundary]['start_s'])
        memory=re.search(rb'\+SYSRAM:(\d+),(\d+)',diag_bytes)
        if memory:row.update(free_heap=int(memory[1]),minimum_free_heap=int(memory[2]))
        diag=re.search(rb'\+UNDIAG:0,([0-9a-f]{48})\r\n',diag_bytes)
        if not diag:raise ValueError(f'Missing build identity in cycle {cycle}')
        row['build_id']=f"{int.from_bytes(bytes.fromhex(diag[1].decode())[:4],'little'):08x}"
        if expected_build and row['build_id']!=expected_build:raise ValueError(f'Unexpected firmware in cycle {cycle}')
        row['framing_errors']=[sum(lo<=e<hi for e in group) for group in faults];assert not any(row['framing_errors']),row
        cycles.append(row)
    done=bytes([0xe7])+b'TSDONE'+bytes([6,0xa5^6]);assert done in tb
    return dict(passed=True,cycles=cycles,samples=len(raw),duration_s=len(raw)/2000000,first_attempt_successes=sum(x['result']==1 and x['attempts']==1 for x in cycles),completed_by_query=sum(x['result']==1 for x in cycles),capture_sha256=hashlib.sha256(raw).hexdigest(),note='Headless polled-UART diagnostic; no video/audio qualification. No persistent network writes.')

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('output',type=Path);p.add_argument('--hardware-root',type=Path,required=True);p.add_argument('--eeprom-snapshot',type=Path,required=True);p.add_argument('--isp-bitclock-us',type=int,choices=[2,4,8,16],default=2);p.add_argument('--expected-build-id');a=p.parse_args()
    hw=a.hardware_root.resolve();out=a.output.resolve();assert not out.exists();os.environ['UZENET_ISP_BITCLOCK_US']=str(a.isp_bitclock_us);sys.path.insert(0,str(hw));from avr_session import Session,ACTIVE
    assert not ACTIVE.exists();out.mkdir(parents=True);session=Session(out/'session',eeprom_snapshot=a.eeprom_snapshot)
    rom=ROOT/'tools/tls-startup/build/TLSSTART.UZE';assert rom.read_bytes()[:6]==b'UZEBOX';result=dict(passed=False,original_avr_restored=False,rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest());capture=None;log=None
    def save():(out/'results.json').write_text(json.dumps(result,indent=2)+'\n')
    def stop(signum,frame):raise InterruptedError(f'Signal {signum}')
    signal.signal(signal.SIGTERM,stop);signal.signal(signal.SIGINT,stop);save()
    import shutil
    source_dir=out/'sources';source_dir.mkdir()
    sources=[Path(__file__),*(ROOT/'tools/tls-startup').glob('*')]
    hashes={}
    for source in sources:
        if source.is_file():
            shutil.copy2(source,source_dir/source.name);hashes[str(source)]=hashlib.sha256(source.read_bytes()).hexdigest()
    (out/'source-sha256.json').write_text(json.dumps(hashes,indent=2)+'\n')
    try:
        log=(out/'logic.log').open('w');capture=subprocess.Popen(['sigrok-cli','--driver','fx2lafw','--config','samplerate=2m','--samples','1200000000','--output-format','binary','--output-file',str(out/'logic.bin')],stdout=log,stderr=subprocess.STDOUT);time.sleep(.5);assert capture.poll() is None
        session.deploy(rom,hw/'esp-reset/build/ESPRESET.UZE');print('Six cold boots;20seconds of untouched startup before each read-only query',flush=True)
        deadline=time.monotonic()+550;cursor=0;done=bytes([0xe7])+b'TSDONE'+bytes([6,0xa5^6]);spec=importlib.util.spec_from_file_location('tls_uart_live',hw/'at-probe/analyze.py');decoder=importlib.util.module_from_spec(spec);spec.loader.exec_module(decoder)
        while capture.poll() is None and time.monotonic()<deadline:
            time.sleep(1)
            with (out/'logic.bin').open('rb') as f:f.seek(max(0,cursor-500000));data=np.frombuffer(f.read(),dtype=np.uint8);cursor=f.tell()
            frames,_=decoder.frames((data&1)!=0,2000000,9600,center_edges=True)
            if done in bytes(x['byte'] for x in frames):print('Complete six-cycle marker received',flush=True);break
        else:raise RuntimeError('No complete survey marker')
        capture.send_signal(signal.SIGINT);capture.wait(timeout=15);log.close();log=None
        result.update(analyze(out/'logic.bin',hw,a.expected_build_id));save();print(json.dumps(result,indent=2),flush=True)
    finally:
        signal.signal(signal.SIGTERM,signal.SIG_IGN);signal.signal(signal.SIGINT,signal.SIG_IGN)
        if capture is not None and capture.poll() is None:capture.terminate();capture.wait(timeout=15)
        if log:log.close()
        try:
            if session.state.get('target_write_attempted') and not session.state.get('restore_verified'):session.restore()
        finally:result['original_avr_restored']=bool(session.state.get('restore_verified'));save()
    assert result['passed'] and result['original_avr_restored'];print('PASS: survey complete and original AVR restored',flush=True)
if __name__=='__main__':main()
