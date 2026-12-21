"""Capture real AVR worlds and measure exact deltas against selected SD assets.
Uses the existing emulator executable; never copies it or opens a network room.
"""
from pathlib import Path
import hashlib,json,os,shutil,socket,subprocess,time
from check_emulator import Api,ROOT,OUT
from level_pack import read_level_pack

REGIONS=((4128,7680),(11840,4224),(80704,16384),(97088,2048),(120000,256))
def joined(data):return b''.join(data[a:a+n] for a,n in REGIONS)
def decode(base,encoded):
    result=bytearray(base);at=0;last=-1
    while True:
        assert at<len(encoded),'missing end'
        block=encoded[at];at+=1
        if block==255:break
        assert last<block<239 and at<len(encoded),'invalid block order'
        last=block;n=encoded[at];at+=1;size=n or 128
        assert n<128 and at+size<=len(encoded),'invalid block size'
        payload=encoded[at:at+size];at+=size;delta=bytearray()
        if not n:delta=payload
        else:
            p=0
            while p<n:
                token=payload[p];p+=1;count=(token&127)+1
                if token&128:
                    assert p+count<=n;delta.extend(payload[p:p+count]);p+=count
                else:delta.extend(bytes(count))
                assert len(delta)<=128
        assert len(delta)==128
        for i,v in enumerate(delta):result[block*128+i]^=v
    assert at==len(encoded),'trailing bytes'
    return bytes(result)

def main():
    d=ROOT/'build/uzenet/snapshot';d.mkdir(parents=True,exist_ok=True)
    cc=os.environ.get('CC','C:/mingw32/bin/gcc.exe');exe=d/'codec-test.exe'
    subprocess.run([cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-I'+str(ROOT/'network'),
                    str(ROOT/'network/snapshot.c'),str(ROOT/'tests/snapshot_test.c'),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
    for pattern in ('GAUNT128.UZE','LVL000.DAT','LVL010.DAT','LVL031.DAT','LVL099.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
        for p in OUT.glob(pattern):
            target=d/p.name
            if not target.exists():
                if p.suffix=='.DAT':
                    try:target.hardlink_to(p.resolve())
                    except OSError:shutil.copy2(p,target)
                else:shutil.copy2(p,target)
    shutil.copy2(OUT/'GAUNT128.UZE',d/'GAUNT128.UZE')
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
    api=None;report={'passed':False,'cases':[]}
    try:
        until=time.monotonic()+20
        while api is None:
            try:api=Api(port)
            except OSError:
                if time.monotonic()>until:raise
                time.sleep(.1)
        symbols={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
        nm=subprocess.check_output(['C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin/avr-nm.exe','-S',str(OUT/'Gauntlet.elf')],text=True)
        fields=next(v for line in nm.splitlines() if len(v:=line.split())==4 and v[3]=='state_fields')
        other_size=int(next(v[1] for line in nm.splitlines() if len(v:=line.split())==4 and v[3]=='other'),16)
        flash=(OUT/'Gauntlet.bin').read_bytes();field_bytes=flash[int(fields[0],16):int(fields[0],16)+int(fields[1],16)]
        def run(label):api.command(f'RUN_TO {symbols[label]//2}');api.wait()
        def read(name,n=1):return int.from_bytes(api.memory('SRAM',symbols[name]&4095,n),'little')
        def write(name,value,n=1):api.command(f'WRITE_MEM SRAM {symbols[name]&4095} '+' '.join(map(str,value.to_bytes(n,'little'))))
        api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
        for level in (0,10,31,99):
            if level:
                write('gauntlet_level_request',level);api.command('STEP_INTO');run('gauntlet_frame_ready')
            assert read('gauntlet_level')==level and not read('s240_error')
            crc=read('gauntlet_asset_crc',2);pack=read_level_pack(d/f'LVL{level:03d}.DAT',crc=crc)
            base=joined(pack+bytes(131072-len(pack)));baseline=d/f'{level:03d}-base.bin';baseline.write_bytes(base)
            for stage in ('arrival','active'):
                if stage=='active':
                    for _ in range(180):api.command('STEP_INTO');run('gauntlet_frame_ready')
                # Use the compiled StateCopy field table on debugger-captured
                # SRAM; do not disturb execution just to take a measurement.
                ram=api.memory('SRAM',0,4096);saved=bytearray()
                for i in range(0,len(field_bytes),2):
                    entry=int.from_bytes(field_bytes[i:i+2],'little');address=((entry&4095)+256)&4095
                    n=(entry>>12)+1
                    if n==16:n=other_size
                    saved.extend((ram+ram)[address:address+n])
                assert len(saved)<=160
                snapshot=bytearray(b''.join(api.memory('SPIRAM',a,n) for a,n in REGIONS))
                snapshot[-256:-256+len(saved)]=saved
                snapshot=bytes(snapshot)
                source=d/f'{level:03d}-{stage}.bin';encoded=source.with_suffix('.delta');source.write_bytes(snapshot)
                result=subprocess.run([str(exe),str(baseline),str(source),str(encoded)],text=True,capture_output=True,check=True)
                assert decode(base,encoded.read_bytes())==snapshot
                size,blocks=map(int,result.stdout.split())
                case=dict(level=level+1,stage=stage,asset_crc=crc,raw_bytes=len(snapshot),delta_bytes=size,changed_blocks=blocks,
                          state_sha256=hashlib.sha256(snapshot).hexdigest(),baseline_sha256=hashlib.sha256(base).hexdigest())
                report['cases'].append(case);print(case,flush=True)
        report['passed']=True
    finally:
        report['scope']='Exact bytes of all legacy snapshot regions, captured from actual AVR; not a network join test.'
        (d/'report.json').write_text(json.dumps(report,indent=2)+'\n')
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()
if __name__=='__main__':main()
