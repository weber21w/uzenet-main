"""Actual headless guest and Room service engine: pixels, clicks and typing."""
from pathlib import Path
import argparse
import json
import struct
import tempfile
import time
from symbos_backend import SymbosBackend
from server import Service,HEADER

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--runtime',type=Path,required=True)
    ap.add_argument('--binary',type=Path,required=True)
    ap.add_argument('--output',type=Path,required=True)
    ap.add_argument('--stream',action='store_true')
    args=ap.parse_args();args.output.mkdir(parents=True,exist_ok=True)
    def ppm(path,pixels,w=320,h=200):
        from desktop import PALETTE
        path.write_bytes(f'P6\n{w} {h}\n255\n'.encode()+bytes(c for pixel in pixels for c in PALETTE[pixel]))
    with tempfile.TemporaryDirectory(prefix='unos-symbos-test-') as root:
        backend=SymbosBackend(args.binary.resolve(),args.runtime.resolve()/'symbosvm.bin',args.runtime.resolve()/'symbosvm.img',root)
        service=Service(desktop_factory=lambda:backend)
        token=0;seq=0;stream_seq=0
        frame=bytearray(248*160//4)
        def call(kind,body):
            nonlocal token,seq
            seq=(seq+1)&65535
            request=HEADER.pack(1,kind,seq,token)+body
            reply=service.handle(42,request)
            assert reply and reply[1]!=255,reply
            token=HEADER.unpack_from(reply)[3]
            if reply[1]==0x85:
                p=9
                for _ in range(reply[8]):
                    tile=struct.unpack_from('<H',reply,p)[0];p+=2
                    if tile&0x8000:
                        data=bytes((reply[p]*85,))*16;p+=1;tile&=0x7fff
                    else:data=reply[p:p+16];p+=16
                    x=(tile%31)*2;y=(tile//31)*8
                    for row in range(8):frame[(y+row)*62+x:(y+row)*62+x+2]=data[row*2:row*2+2]
            return reply
        try:
            call(7 if args.stream else 5,bytes((31,20,2))+b'SYMTEST'[:6])
            def poll(x=76,y=8,b=0,key=0,px=0,py=0):
                nonlocal stream_seq
                service.tick()
                body=struct.pack('<BHHBBB',key,x,y,b,px,py)
                if args.stream:
                    from line_desktop import iter_commands,apply_command
                    compact=bytes((key,x&255,y,(x>>8)|(b<<1),0,0,0,0))
                    reply=call(8,compact+struct.pack('<HBB',stream_seq,64,(py<<4)|px))
                    for _,packet in service.stream_packets():
                        serial=HEADER.unpack_from(packet)[2]
                        if serial==stream_seq:continue
                        assert serial==(stream_seq+1)&65535
                        for command in iter_commands(packet[8:]):apply_command(frame,command)
                        stream_seq=serial
                    return reply
                return call(6,body)
            def wait(seconds,**kw):
                end=time.monotonic()+seconds
                while time.monotonic()<end:poll(**kw);time.sleep(.02)
            wait(8)
            deadline=time.monotonic()+60
            def guest_ready():
                return backend.pixels and sum(backend.pixels[y*320+x]==1 for y in range(16) for x in range(64,90))>40
            while not guest_ready() and time.monotonic()<deadline:wait(.2)
            assert guest_ready(),'guest application disk/Wordpad icon not ready'
            assert backend.process.poll() is None,'guest exited'
            assert (backend.root/'disk.img').stat().st_mode&0o200,'private guest disk is read-only'
            assert backend.pixels and len(set(backend.pixels))==4,'guest display blank'
            before=backend.pixels
            ppm(args.output/'before.ppm',before)
            # Aim inside the icon, above its filename/rename hit region.
            wait(.08,b=1);wait(.08);wait(.08,b=1);wait(3)
            opened=backend.pixels
            ppm(args.output/'opened.ppm',opened)
            (args.output/'probe.json').write_text(json.dumps({'pointer':backend.pointer,'target':backend.target,
                'mouse_events':list(backend.mouse_events),'changed':sum(a!=b for a,b in zip(before,opened))}))
            assert sum(a!=b for a,b in zip(before,opened))>1000,'Wordpad did not open'
            for key in b'unos remote gui':
                poll(key=key);wait(.12)
            wait(2)
            typed=backend.pixels
            assert sum(a!=b for a,b in zip(opened,typed))>50,'guest keyboard did not change document'
            assert not backend.keys and backend.active_key is None
            ppm(args.output/'symbos.ppm',typed,320,200)
            for _ in range(250):
                reply=poll()
                if args.stream:
                    sender=service.sessions[token].desktop
                    if not sender.pending and stream_seq==sender.serial:break
                    time.sleep(.004)
                elif reply[1]==0x83:break
            unpack=bytes((v>>shift)&3 for v in frame for shift in (6,4,2,0))
            ppm(args.output/'viewport.ppm',unpack,248,160)
            assert unpack==b''.join(typed[y*320:y*320+248] for y in range(160))
            if args.stream:
                for px,py in ((9,0),(9,5),(0,0)):
                    for _ in range(500):
                        poll(px=px,py=py)
                        sender=service.sessions[token].desktop
                        if not sender.pending and stream_seq==sender.serial:break
                        time.sleep(.004)
                    else:raise AssertionError('panned stream did not converge')
                    unpack=bytes((v>>shift)&3 for v in frame for shift in (6,4,2,0))
                    assert unpack==b''.join(backend.pixels[(y+py*8)*320+px*8:(y+py*8)*320+px*8+248] for y in range(160))
                print('PASS: actual SymbOS stream horizontal/vertical/diagonal pans, exact viewport convergence',flush=True)
            print('PASS: actual SymbOS guest, Room transactions, Wordpad double click, remote typing, exact viewport convergence',flush=True)
        finally:service.close()

if __name__=='__main__':main()
