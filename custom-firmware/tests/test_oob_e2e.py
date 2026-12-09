"""Live TLS/UDP Room + production ESP client/UART, chat concurrent with inputs.
No device flashing, deployment or claim about physical Wi-Fi timing.
"""
import ctypes as C
import json, os, pathlib, socket, ssl, struct, subprocess, tempfile, time
from test_relay_e2e import ROOT, ROOM, run, cert, read_record

def main():
    with tempfile.TemporaryDirectory(prefix='un-oob-') as directory:
        tmp=pathlib.Path(directory);crt,key=cert(tmp,'localhost')
        devices=[cert(tmp,'oob'+str(i)) for i in range(4)]
        with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
        exe,libfile=tmp/'room',tmp/'client.so'
        run('cc','-std=gnu11','-O2','-Wall','-Wextra','-Werror','-pthread',
            f'-DPORT={port}',f'-DUDP_PORT={port}','-DUZENET_TEST_IDENTITY_UID=1',
            '-DUZENET_TEST_IDENTITY_PERMISSIONS=96',f'-DCERT_FILE="{crt}"',f'-DKEY_FILE="{key}"',
            '-o',exe,ROOM/'uzenet-room-server.c',ROOT.parent/'uzenet-identity/uzenet-identity-client.c','-lssl','-lcrypto')
        run('cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared','-I'+str(ROOT/'include'),
            *[ROOT/'src'/('un_'+n+'.c') for n in ('wire','relay','client','direct','pace','oob','game')],
            ROOT/'tests/relay_crypto.c',ROOT/'tests/pacing_harness.c','-lcrypto','-o',libfile)
        lib=C.CDLL(str(libfile));buf=C.create_string_buffer
        def control(i):
            ctx=ssl.create_default_context(cafile=str(crt));ctx.check_hostname=False;ctx.load_cert_chain(*map(str,devices[i]))
            return ctx.wrap_socket(socket.create_connection(('127.0.0.1',port),timeout=2),server_hostname='localhost')
        def command(i,op,p,now):
            reply=buf(26);n=lib.probe_command(i,op,p,len(p),now,reply)
            assert n and reply.raw[0]==op|128,(i,op,reply.raw[:n])
            return reply.raw[1:n]
        def contents(i,message):return bytes((j*17+i*13+message)&255 for j in range(128))
        def upload(i,message,dest,now):
            data=contents(i,message)
            for off in range(0,128,18):
                p=struct.pack('<HBBBB',message,dest,3,128,off)+data[off:off+18]
                assert command(i,0x25,p,now)[2]==0
                assert command(i,0x25,p,now)[2]==0
        reports=[]
        with (tmp/'room.log').open('w+') as log:
            server=subprocess.Popen([str(exe)],stdout=log,stderr=log,env={**os.environ,'UZENET_UN_RELAY_IPV4':'127.0.0.1'})
            try:
                for _ in range(100):
                    try:s=control(0);s.close();break
                    except OSError:time.sleep(.03)
                else:raise AssertionError('Room startup failed')
                for counts,direct,redundant in (([1,1],False,False),([1,1,1,1],True,True),([2,2],True,False)):
                    total=sum(counts);count=len(counts);all_mask=(1<<total)-1
                    controls=[];sockets=[];tickets=[];now=1000
                    for i,seats in enumerate(counts):
                        lib.probe_game_reset(i)
                        cfg=b'OOB-GAME'+struct.pack('<II',1,9000+len(reports))+bytes([seats,total,2|(128 if redundant else 0)])
                        req=buf(25);assert lib.probe_begin(i,cfg,struct.pack('<I',i+50),now,req)
                        s=control(i);controls.append(s);s.sendall(req.raw);ticket=read_record(s,b'UNCT',68)
                        assert ticket[4]==(7 if redundant else 6) and ticket[5]==0
                        assert lib.probe_ticket(i,ticket,now);tickets.append(ticket)
                        u=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);u.bind(('127.0.0.1',0));u.setblocking(False);sockets.append(u)
                    frames=[0]*count;attempts=[0]*count;started=None;uploaded=[0]*count;received=[set() for _ in counts]
                    # message 1 broadcast, message 2 private to next console's first seat.
                    expected=[{(j,1) for j in range(count) if j!=i}|{((i-1)%count,2)} for i in range(count)]
                    epoch=time.monotonic();deadline=epoch+25;serial=0;dropped=0;direct_oob=0;relay_oob=0;flagged=0;busy=0
                    def send(i,p,dst):
                        nonlocal serial,dropped,direct_oob,relay_oob
                        wire=p.raw[:48+8*(p.raw[23]>>6)];kind=wire[4]
                        if kind in (0x45,0x46):direct_oob+=1
                        if kind in (11,12):relay_oob+=1
                        if kind in (11,12,0x45,0x46):
                            serial+=1
                            if serial%7==0:dropped+=1;return
                        # Break every direct path mid-session, while leases stay live.
                        if started and now-started>=1600 and dst[1]!=port:return
                        sockets[i].sendto(wire,dst)
                        if kind in (11,12,0x45,0x46) and serial%11==0:sockets[i].sendto(wire,dst)
                    while time.monotonic()<deadline:
                        now=1000+int((time.monotonic()-epoch)*1000)
                        assert all(lib.probe_state(i)!=5 for i in range(count)),[(i,lib.probe_error(i)) for i in range(count)]
                        if started is None and all(lib.probe_state(i)==4 for i in range(count)):
                            started=now
                            for i in range(count):
                                command(i,0x22,bytes(5),now)
                                # Offers establish seat routing even in relay-only operation.
                                for j in range(count):
                                    if i==j:continue
                                    controls[i].sendall(bytes([0x7b,j]));offer=read_record(controls[i],b'UNCP',68)
                                    assert offer[5]==0 and lib.probe_offer(i,offer,now)
                        for i in range(count):
                            if started is not None and now>=attempts[i]:
                                attempts[i]=now+16;f=frames[i];mask=tickets[i][23]
                                local=b''.join(struct.pack('<H',(f*31+seat*13)&65535) for seat in range(total) if mask&(1<<seat))
                                r=command(i,0x14,bytes([f&255,f&255,f&255])+local,now)
                                if r[1]&0x40:flagged+=1
                                at=4
                                for seat in range(total):
                                    if mask&(1<<seat):continue
                                    if r[1]&(1<<seat):assert struct.unpack('<H',r[at:at+2])[0]==(f*31+seat*13)&65535
                                    at+=2
                                if r[1]&0x80 and r[1]&15==all_mask:frames[i]+=1
                                if not uploaded[i]:upload(i,1,all_mask^mask,now);uploaded[i]=1
                                elif uploaded[i]==1 and command(i,0x28,b'',now)[2]==3:
                                    m=tickets[(i+1)%count][23];upload(i,2,m&-m,now);uploaded[i]=2
                                elif uploaded[i]==2 and now-started<2200:
                                    m=tickets[(i+1)%count][23]
                                    r=command(i,0x25,struct.pack('<HBBBBB',3,m&-m,3,1,0,55),now)
                                    if r[2]:busy+=1
                                    else:raise AssertionError('Unread receiver must backpressure third message')
                                if now-started>=2400:
                                    first=command(i,0x26,bytes([4,0,14]),now)
                                    if first[0]!=4:
                                        source=first[0];message=struct.unpack('<I',first[1:5])[0]
                                        assert (source,message) in expected[i] and (source,message) not in received[i]
                                        data=bytearray(first[10:]);assert first[8]==128 and first[7]==3
                                        assert first[5]==tickets[source][23]
                                        dest=(all_mask^tickets[source][23])&tickets[i][23] if message==1 else tickets[i][23]&-tickets[i][23]
                                        assert first[6]==dest
                                        while len(data)<128:
                                            p=bytes([source,len(data),14]);r=command(i,0x26,p,now)
                                            assert command(i,0x26,p,now)==r;data.extend(r[10:])
                                        assert data==contents(source,message)
                                        ack=bytes([source])+struct.pack('<I',message)
                                        assert command(i,0x27,ack,now)==ack and command(i,0x27,ack,now)==ack
                                        received[i].add((source,message))
                            p=buf(72)
                            if lib.probe_next(i,now,p):
                                for j in range(count):
                                    q=buf(72);dst=buf(6)
                                    if lib.probe_direct_input(i,j,p,now,q,dst):send(i,q,(socket.inet_ntoa(dst.raw[:4]),struct.unpack('<H',dst.raw[4:])[0]))
                                send(i,p,('127.0.0.1',port))
                            if direct:
                                for j in range(count):
                                    dst=buf(6)
                                    if lib.probe_direct_next(i,j,now,p,dst):send(i,p,(socket.inet_ntoa(dst.raw[:4]),struct.unpack('<H',dst.raw[4:])[0]))
                            for next_fn in (lib.probe_pacing_next,lib.probe_oob_next):
                                dst=buf(6)
                                if next_fn(i,now,p,dst):send(i,p,(socket.inet_ntoa(dst.raw[:4]),struct.unpack('<H',dst.raw[4:])[0]))
                            for _ in range(64):
                                try:data,source=sockets[i].recvfrom(100)
                                except BlockingIOError:break
                                if source==('127.0.0.1',port):lib.probe_receive(i,data,len(data),now)
                                else:lib.probe_direct_receive(i,data,len(data),socket.inet_aton(source[0])+struct.pack('<H',source[1]),now)
                        if min(frames)>=250 and received==expected and all(command(i,0x28,b'',now)[2]==3 for i in range(count)):break
                        time.sleep(.001)
                    assert min(frames)>=250 and received==expected,(frames,received,expected)
                    assert dropped and busy and flagged and relay_oob and (not direct or direct_oob)
                    reports.append(dict(seats=counts,direct_then_fallback=direct,redundant=redundant,frames=frames,
                        messages=sum(map(len,received)),dropped=dropped,busy_replies=busy,pending_flags=flagged,
                        direct_oob_packets=direct_oob,relay_oob_packets=relay_oob))
                    for s in controls:s.sendall(b'\x7a');read_record(s,b'UNCX',4);s.close()
                    for s in sockets:s.close()
                    time.sleep(2.1)
                (ROOT/'build/oob-e2e.json').write_text(json.dumps(dict(status='passed',scenarios=reports),indent=2)+'\n')
                print('PASS: live OOB direct/relay/fallback, two/four/multi-local seats, broadcast/private, loss/duplicates, unread backpressure, UART retries, 250+ concurrent gameplay frames')
                print(json.dumps(reports))
            finally:
                server.terminate()
                try:server.wait(timeout=3)
                except subprocess.TimeoutExpired:server.kill();server.wait()

if __name__=='__main__':main()
