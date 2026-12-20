"""Stage a CRC-verified return ROM/plan, run the probe, and collect physical evidence.

Only AVR /v1/update is used. Firmware staging is an SD-write transport; its
commit endpoint is never called and its journal is discarded before launch.
"""
from pathlib import Path
import argparse,hashlib,http.client,json,socket,struct,sys,threading,time,zlib

root=Path(__file__).resolve().parent
sys.path.insert(0,str(root.parent/'tools'))
from rigctl import RigClient,active_image

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--host',default='192.168.0.11')
    p.add_argument('--plan',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('--timeout',type=int,default=600)
    a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
    normal=(root/'normal-backup.bin').read_bytes();plan=a.plan.read_bytes()
    assert len(normal)==61952 and zlib.crc32(normal)==0xc7c48ab1
    assert len(plan)==512 and plan[:8]==b'UNSPIP01' and plan[11]==0
    assert struct.unpack_from('<I',plan,28)[0]==zlib.crc32(plan[:28])
    rom=root/'SPI_PROBE.UZE';image=active_image(rom);stage=normal+plan
    manifest=dict(scope='physical console',rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),
        normal_sha256=hashlib.sha256(normal).hexdigest(),plan_hex=plan[:32].hex(),
        esp_flash_changed=False,staged_verified=0)
    def save(): (a.output/'deployment.json').write_text(json.dumps(manifest,indent=2)+'\n')
    client=RigClient(a.host)
    def call(method,path,body=None,headers=None):
        for attempt in range(5):
            try:return client.request(method,path,body,headers,timeout=20)
            except (OSError,http.client.HTTPException,ValueError) as e:
                manifest['last_transport_retry']=str(e);save()
                if attempt==4:raise
                time.sleep(2)
    # Bind first: failure here must happen before changing anything on the rig.
    listener=socket.socket();listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
    listener.bind(('0.0.0.0',33336));listener.listen(1);listener.settimeout(a.timeout)
    finished=threading.Event();raw=bytearray()
    def collect():
        try:
            c,peer=listener.accept();manifest['log_peer']=peer;save()
            print('Physical probe connected:',peer,flush=True)
            with c,(a.output/'raw.csv').open('wb') as f:
                c.settimeout(a.timeout)
                while b'#RESTORED\n' not in raw:
                    b=c.recv(4096)
                    if not b:break
                    raw.extend(b);f.write(b);f.flush();print(b.decode('ascii','replace'),end='',flush=True)
            if b'#RESTORED\n' in raw:finished.set()
        except Exception as e:
            manifest['log_error']=str(e);save()
    try:
        before=call('GET','/v1/status');manifest['before']=before
        assert before['build']==27 and not before['running'] and before['writes_enabled']
        call('POST','/v1/firmware/begin',struct.pack('<III',len(stage),0,zlib.crc32(stage)))
        for offset in range(0,len(stage),4096):
            chunk=stage[offset:offset+4096]
            call('POST','/v1/firmware/chunk',chunk,{'X-Image-CRC32':f'{zlib.crc32(chunk):08x}','X-Flash-Offset':str(offset)})
            manifest['staged_verified']=offset+len(chunk);save()
            print('Return image + plan readback verified:',offset+len(chunk),'/',len(stage),flush=True)
        st=call('GET','/v1/firmware/stage');manifest['stage']=st
        assert st['next']==len(stage) and st['size']==len(stage) and st['crc32']==f'{zlib.crc32(stage):08x}'
        manifest['discard']=call('POST','/v1/firmware/discard',b'');save()
        threading.Thread(target=collect,daemon=True).start()
        # Compact, paced HTTP matches the hardware-tested UNTestRig uploader.
        with socket.create_connection((a.host,8080),15) as s:
            s.settimeout(90)
            s.sendall(f'POST /v1/update HTTP/1.1\r\nContent-Length: {len(image)}\r\nX-Image-CRC32: {zlib.crc32(image):08x}\r\n\r\n'.encode());time.sleep(.5)
            for offset in range(0,len(image),1024):s.sendall(image[offset:offset+1024]);time.sleep(.02)
            r=http.client.HTTPResponse(s);r.begin();manifest['update_status']=r.status;manifest['update_reply']=r.read().decode();save()
            assert r.status==202,manifest
        print('Probe accepted; waiting for batch records.',flush=True)
        deadline=time.monotonic()+a.timeout
        while not finished.is_set() and time.monotonic()<deadline:finished.wait(1)
        manifest['restore_message']=finished.is_set();save()
        # Do not send control requests during the timed experiment.
        deadline=time.monotonic()+90
        while time.monotonic()<deadline:
            try:
                after=client.request('GET','/v1/status',timeout=3)
                if after['build']==27:manifest['after']=after;break
            except (OSError,http.client.HTTPException,ValueError):pass
            time.sleep(2)
        assert 'after' in manifest,'normal TestRig did not return; inspect raw log and SD'
        # Independently recover persisted rows. Capture i = file offset 124928+512*i.
        recovered=bytearray()
        for row in range(199):
            time.sleep(.1)
            c=http.client.HTTPConnection(a.host,8080,timeout=10)
            try:
                c.request('GET',f'/v1/capture/{121+row}');r=c.getresponse();data=r.read()
                assert r.status==200 and len(data)==512
            finally:c.close()
            line=data.split(b'\0',1)[0];recovered.extend(line)
            if line.startswith(b'#DONE'):break
        (a.output/'sd-results.csv').write_bytes(recovered)
        manifest['sd_rows']=row+1;manifest['passed_recovery']=True;save()
        print('Normal UNTestRig 27 returned; persisted results collected.',flush=True)
    finally:save();listener.close()

if __name__=='__main__':main()
