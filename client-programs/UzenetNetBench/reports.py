"""CRC-checked independent GPIO reports; no network connection is required."""
from pathlib import Path
import hashlib,importlib.util,zlib
import numpy as np
import protocol

MAGIC={b'UZNP01':2,b'UZNR01':60,b'UZNF01':60,b'UZND01':26,b'UZNE01':4,b'UZNI01':2,b'UZNT01':64,b'UZNS01':4,b'UZNB01':18,b'UZNU01':28,b'UZNC01':2,b'UZNG01':27,b'UZNV01':13}
def records(data):
    data=bytes(data)
    out=[];i=0
    while i+10<=len(data):
        magic=data[i:i+6];length=MAGIC.get(magic)
        if length is None:i+=1;continue
        end=i+6+length+4
        if end>len(data):i+=1;continue
        if zlib.crc32(data[i:end-4])&0xffffffff!=int.from_bytes(data[end-4:end],'little'):i+=1;continue
        payload=data[i+6:end-4]
        if magic==b'UZNP01':
            if not 1<=payload[0]<=6 or payload[1]:i+=1;continue
            row=dict(kind='stage',stage=payload[0])
        elif magic==b'UZND01':
            if payload[0]>2 or payload[1]>10:i+=1;continue
            row=dict(kind='diagnostic',after=bool(payload[0]),sample=payload[0],page=payload[1],words=[int.from_bytes(payload[n:n+4],'little')for n in range(2,26,4)])
        elif magic==b'UZNV01':
            row=dict(kind='generator-result',AT_result=payload[0],queued_wire_bytes=int.from_bytes(payload[1:5],'little'),elapsed_ms=int.from_bytes(payload[5:9],'little'),code=int.from_bytes(payload[9:13],'little'))
        elif magic==b'UZNG01':
            if payload[0]>2 or not 1<=payload[1]<=5 or (payload[2]!=255 and payload[2]>=32):i+=1;continue
            row=dict(kind='packet-event',sample=payload[0],stage=payload[1],index=payload[2],words=[int.from_bytes(payload[n:n+4],'little')for n in range(3,27,4)])
        elif magic==b'UZNE01':
            if payload[0]>2:i+=1;continue
            row=dict(kind='diagnostic-summary',after=bool(payload[0]),sample=payload[0],at_result=payload[1],valid_pages=int.from_bytes(payload[2:4],'little'))
        elif magic==b'UZNI01':
            row=dict(kind='idle',at_responding=bool(payload[0]),status=payload[1])
        elif magic==b'UZNC01':
            if payload[0]>2 or payload[1]>2:i+=1;continue
            row=dict(kind='socket-close',mode_result=payload[0],close_result=payload[1],close_confirmed=payload[1]==1)
        elif magic==b'UZNT01':
            if payload[0]>2 or payload[2]>61:i+=1;continue
            row=dict(kind='diagnostic-text',after=bool(payload[0]),sample=payload[0],chunk=payload[1],text=payload[3:3+payload[2]].decode('ascii',errors='replace'))
        elif magic==b'UZNS01':
            if payload[0]>2:i+=1;continue
            row=dict(kind='diagnostic-text-summary',after=bool(payload[0]),sample=payload[0],truncated=bool(payload[1]),length=int.from_bytes(payload[2:4],'little'))
        elif magic==b'UZNB01':
            row=dict(kind='failed-header',phase=payload[0],mode=payload[1],expected_seq=int.from_bytes(payload[2:6],'little'),
                received_seq=int.from_bytes(payload[12:16],'little'),header_hex=payload[6:18].hex())
        elif magic==b'UZNU01':
            names=('planned','unique','duplicates','out_of_order','first_missing','highest_plus_one','active_rx_ticks')
            row=dict(kind='UDP-summary',**dict(zip(names,(int.from_bytes(payload[n:n+4],'little')for n in range(0,28,4)))))
        else:
            try:decoded=protocol.result(payload)
            except protocol.ProtocolError:i+=1;continue
            row=dict(kind='final'if magic==b'UZNF01'else'phase',result=decoded,payload_hex=payload.hex())
        out.append(dict(row,offset=i,end=end));i=end
    return out

def decoder():
    root=Path('/home/datastream/dev/uzenet-master/build/radio-network-matrix-20261128')
    proof=__import__('json').loads((root/'uart-fast-verified.json').read_text());assert proof['exact_equivalence_passed']
    for name,digest in proof['sha256'].items():assert hashlib.sha256((root/name).read_bytes()).hexdigest()==digest
    spec=importlib.util.spec_from_file_location('netbench_verified_uart',root/'uart_fast.py');uart=importlib.util.module_from_spec(spec);spec.loader.exec_module(uart)
    return uart

def diagnostic_texts(records):
    out=[]
    for summary in (r for r in records if r['kind']=='diagnostic-text-summary'):
        sample=summary.get('sample',int(summary['after']))
        chunks=[r for r in records if r['kind']=='diagnostic-text'and r.get('sample',int(r['after']))==sample]
        chunks.sort(key=lambda r:r['chunk']);joined=''.join(r['text']for r in chunks)
        try:length=len(joined.encode('ascii'))
        except UnicodeEncodeError:length=-1
        complete=[r['chunk']for r in chunks]==list(range(len(chunks)))and length==summary['length']
        out.append(dict(after=summary['after'],sample=sample,truncated=summary['truncated'],complete=complete,text=joined))
    return out

def capture_records(path,uart=None,rate=2000000):
    uart=uart or decoder();path=Path(path);found={};stride=8000000;overlap=250000
    with path.open('rb')as f:
        size=path.stat().st_size
        for base in range(0,size,stride):
            lo=max(0,base-overlap);hi=min(size,base+stride);f.seek(lo)
            raw=np.frombuffer(f.read(hi-lo),dtype=np.uint8)
            frames,errors=uart.frames((raw&32)!=0,rate,9600,error_times=True)
            data=bytes(r['byte']for r in frames)
            for record in records(data):
                start=frames[record['offset']]['start_s'];end=frames[record['end']-1]['end_s']
                if any(start<=t<end for t in errors):raise ValueError('GPIO report contains a UART framing error')
                key=round(start*rate)+lo;found[key]=dict(record,start_s=key/rate,end_s=end+lo/rate)
    return [found[k]for k in sorted(found)]
