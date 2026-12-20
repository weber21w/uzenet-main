#!/usr/bin/env python3
"""Stage firmware with retryable CRC-checked SD chunks, then commit once."""
import argparse,hashlib,http.client,json,struct,time,zlib
from pathlib import Path
from rigctl import RigClient,timing

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('host');p.add_argument('firmware',type=Path)
    p.add_argument('--offset',type=lambda s:int(s,0),default=0x10000)
    p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();data=a.firmware.read_bytes();crc=zlib.crc32(data)
    if not data or a.offset<0 or a.offset%4096 or a.offset+((len(data)+4095)&~4095)>4194304:
        p.error('invalid firmware size or aligned flash destination')
    client=RigClient(a.host);record=dict(sha256=hashlib.sha256(data).hexdigest(),size=len(data),offset=a.offset,crc32=f'{crc:08x}',chunks=0,retries=0,committed=False)
    started=time.monotonic()
    def call(method,path,body=None,headers=None):
        for attempt in range(12):
            try:return client.request(method,path,body,headers,timeout=20)
            except (OSError,http.client.HTTPException,ValueError) as error:
                record['retries']+=1;record['last_retry']=str(error)
                if attempt==11:raise
                time.sleep(3)
    try:
        before=call('GET','/v1/status')
        if before['build']<22:raise RuntimeError('requires UNTestRig build 22')
        try:stage=call('GET','/v1/firmware/stage')
        except RuntimeError as error:
            if 'HTTP 404' not in str(error):raise
            stage=None
        if not stage or any(stage[k]!=v for k,v in [('size',len(data)),('offset',a.offset),('crc32',f'{crc:08x}')]):
            call('POST','/v1/firmware/begin',struct.pack('<III',len(data),a.offset,crc));position=0
        else:position=stage['next']
        record['resumed_at']=position
        while position<len(data):
            chunk=data[position:position+4096]
            call('POST','/v1/firmware/chunk',chunk,{'X-Image-CRC32':f'{zlib.crc32(chunk):08x}','X-Flash-Offset':str(position)})
            position+=len(chunk);record['staged']=position;record['chunks']+=1
            if not position%16384 or position==len(data):print(f'Staged and readback-verified {position}/{len(data)}',flush=True)
        # Commit is deliberately not retried: losing its HTTP response may
        # mean flashing already began. Reconcile through the run result.
        try:record['commit_reply']=client.request('POST','/v1/firmware/commit',b'',timeout=60)
        except (OSError,http.client.HTTPException) as error:record['commit_reply_error']=str(error)
        record['committed']=True;print('Waiting for flash/reconnect result.',flush=True)
        result=client.wait(before['run'],300);record['result']=timing(result)
        record['passed']=bool(result['passed'] and result['flash_phase']==9)
    except Exception as error:
        record['error']=str(error);record['passed']=False
    finally:
        record['wall_seconds']=time.monotonic()-started
        a.output.write_text(json.dumps(record,indent=2)+'\n')
        print(json.dumps(record,indent=2),flush=True)
    if not record['passed']:raise SystemExit(1)
if __name__=='__main__':main()
