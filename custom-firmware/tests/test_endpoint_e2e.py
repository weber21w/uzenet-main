"""Real Room TLS/UDP, v4 ESP-owned EXCHANGE handler, and independently paced AVR models.
No hardware, deployment or Internet-latency claim. Each test uses fresh leases.
"""
import ctypes as C
import json, os, pathlib, socket, ssl, struct, subprocess, tempfile, time
from test_relay_e2e import ROOT, ROOM, run, cert, read_record


def main():
    with tempfile.TemporaryDirectory(prefix='un-pace-') as directory:
        tmp = pathlib.Path(directory)
        crt, key = cert(tmp, 'localhost')
        devices = [cert(tmp, 'pace'+str(i)) for i in range(4)]
        with socket.socket() as s:
            s.bind(('127.0.0.1', 0)); port = s.getsockname()[1]
        exe, libfile = tmp/'room', tmp/'client.so'
        run('cc', '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror', '-pthread',
            f'-DPORT={port}', f'-DUDP_PORT={port}', '-DUZENET_TEST_IDENTITY_UID=1',
            '-DUZENET_TEST_IDENTITY_PERMISSIONS=96', f'-DCERT_FILE="{crt}"', f'-DKEY_FILE="{key}"',
            '-o', exe, ROOM/'uzenet-room-server.c',
            ROOT.parent/'uzenet-identity/uzenet-identity-client.c', '-lssl', '-lcrypto')
        run('cc', '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror', '-fPIC', '-shared',
            '-I'+str(ROOT/'include'), *[ROOT/'src'/('un_'+n+'.c') for n in
                ('wire', 'relay', 'client', 'direct', 'pace', 'oob', 'game', 'endpoint', 'services')],
            ROOT/'tests/relay_crypto.c', ROOT/'tests/endpoint_harness.c', '-lcrypto', '-o', libfile)
        lib = C.CDLL(str(libfile)); buf = C.create_string_buffer
        def control(i):
            ctx = ssl.create_default_context(cafile=str(crt)); ctx.check_hostname = False
            ctx.load_cert_chain(*map(str, devices[i]))
            return ctx.wrap_socket(socket.create_connection(('127.0.0.1',port),timeout=2),server_hostname='localhost')
        def wire(p): return p.raw[:48+8*(p.raw[23]>>6)]
        def endpoint(s):
            host, p = s.getsockname(); return socket.inet_aton(host)+struct.pack('<H',p)
        reports = []
        with (tmp/'room.log').open('w+') as log:
            server = subprocess.Popen([str(exe)],stdout=log,stderr=log,
                env={**os.environ,'UZENET_UN_RELAY_IPV4':'127.0.0.1'})
            try:
                for _ in range(100):
                    try: s=control(0);s.close();break
                    except OSError: time.sleep(.03)
                else: raise AssertionError('Room startup failed')
                for count, direct, deferred, automatic in (
                    (2,False,False,False),(4,True,False,False),(2,False,True,False),(4,True,True,False),
                    (2,False,False,True),(4,True,False,True)):
                    controls=[]; sockets=[]; tickets=[]; now=1000
                    for i in range(count):
                        lib.probe_game_reset(i)
                        lib.probe_defer(i,deferred)
                        if automatic:lib.probe_auto(i)
                        cfg=b'PACEGAME'+struct.pack('<II',1,8000+count)+bytes([1,count,0x82])
                        req=buf(25); assert lib.probe_begin(i,cfg,struct.pack('<I',i+10),now,req)
                        s=control(i);controls.append(s);s.sendall(req.raw)
                        ticket=read_record(s,b'UNCT',68);assert ticket[4]==7 and ticket[5]==0
                        assert lib.probe_ticket(i,ticket,now);tickets.append(ticket)
                        u=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);u.bind(('127.0.0.1',0));u.setblocking(False);sockets.append(u)
                    frame=[0]*count; tags=[0]*count; attempts=[1000]*count; waits=[0]*count; pending=[False]*count
                    started=False; offered=False; ready=[False]*count; hashes=[0]*count; checks=[0]*count
                    def command(i,op,args=b''):
                        tags[i]=(tags[i]+1)&255;reply=buf(26)
                        payload=bytes([tags[i],op])+args
                        n=lib.probe_command(i,0x30,payload,len(payload),now,reply)
                        return reply.raw[:n]
                    epoch=time.monotonic();deadline=epoch+30; max_gap=0; tick_count=0; peer_packets=0; relay_probes=0
                    while min(frame)<600 and time.monotonic()<deadline:
                        # Metadata shares the production relay's real 20-ms
                        # budget. Do not accelerate its clock past the server.
                        if automatic:now=1000+int((time.monotonic()-epoch)*1000)
                        else:now+=2
                        assert all(lib.probe_state(i)!=5 for i in range(count)), [(i,lib.probe_error(i)) for i in range(count)]
                        for i in range(count):lib.probe_tick(i,now)
                        if not offered and all(lib.probe_state(i)==4 for i in range(count)):
                            offered=True
                            if direct:
                                for i in range(count):
                                    for j in range(count):
                                        if i==j:continue
                                        controls[i].sendall(bytes([0x7b,j]));offer=read_record(controls[i],b'UNCP',68)
                                        assert offer[5]==0 and lib.probe_offer(i,offer,now)
                        if offered and not started:
                            for i in range(count):
                                if ready[i]:continue
                                reply=command(i,2)
                                if len(reply)==10:
                                    assert reply[2]==0x80;ready[i]=True
                                    if automatic:
                                        seat=(tickets[i][23]&-tickets[i][23]).bit_length()-1
                                        name=('Player'+str(seat)).encode()
                                        assert command(i,16,bytes([seat,0,len(name)])+name)[2]==0x80
                                else:assert automatic and len(reply)==3 and not reply[2],reply
                            started=all(ready)
                            if started:assert len({lib.probe_delay(i) for i in range(count)})==1
                        for i in range(count):
                            if started and frame[i]<600 and now>=attempts[i]:
                                # Deliberately magnify rate mismatch for a short socket test.
                                attempts[i]=now+(16 if i==0 else 18)
                                f=frame[i];mask=tickets[i][23];seat=(mask&-mask).bit_length()-1
                                value=(f*31+seat*13)&65535
                                reply=buf(26)
                                if pending[i]:n=lib.probe_service(i,now,reply)
                                else:
                                    tags[i]=(tags[i]+1)&255
                                    payload=bytes([tags[i],3])+struct.pack('<H',value)
                                    n=lib.probe_command(i,0x30,payload,4,now,reply);tick_count+=1
                                if not n:
                                    assert deferred
                                    pending[i]=True;attempts[i]=now+2
                                else:
                                    assert n in (3,3+2*count) and reply.raw[0]==0xb1 and reply.raw[1]==tags[i], (i,f,n,reply.raw[:n])
                                    pending[i]=False
                                # Lockstep game: RUN permits timing; actual inputs still required.
                                if n and reply.raw[2]&0x80:
                                    delay=lib.probe_delay(i)
                                    for seat in range(count):
                                        expected=0 if f<delay else ((f-delay)*31+seat*13)&65535
                                        assert struct.unpack_from('<H',reply.raw,3+2*seat)[0]==expected
                                        hashes[i]=(hashes[i]*33+expected)&0xffffffff
                                    frame[i]+=1
                                    if automatic and f%100==99:
                                        check=command(i,18,struct.pack('<II',f,hashes[i]))
                                        assert check[2]==0x80,check;checks[i]+=1
                                elif n: waits[i]+=1
                            p=buf(72)
                            if lib.probe_next(i,now,p):
                                for j in range(count):
                                    q=buf(72);dst=buf(6)
                                    if lib.probe_direct_input(i,j,p,now,q,dst):
                                        sockets[i].sendto(wire(q),(socket.inet_ntoa(dst.raw[:4]),struct.unpack('<H',dst.raw[4:])[0]))
                                sockets[i].sendto(wire(p),('127.0.0.1',port))
                            for j in range(count):
                                dst=buf(6)
                                if lib.probe_direct_next(i,j,now,p,dst):
                                    sockets[i].sendto(wire(p),(socket.inet_ntoa(dst.raw[:4]),struct.unpack('<H',dst.raw[4:])[0]))
                            dst=buf(6)
                            if lib.probe_pacing_next(i,now,p,dst):
                                if p.raw[4] in (0x43,0x44):peer_packets+=1
                                else:relay_probes+=1
                                sockets[i].sendto(wire(p),(socket.inet_ntoa(dst.raw[:4]),struct.unpack('<H',dst.raw[4:])[0]))
                            if lib.probe_oob_next(i,now,p,dst):
                                sockets[i].sendto(wire(p),(socket.inet_ntoa(dst.raw[:4]),struct.unpack('<H',dst.raw[4:])[0]))
                            for _ in range(64):
                                try:data,source=sockets[i].recvfrom(100)
                                except BlockingIOError:break
                                if source==('127.0.0.1',port):lib.probe_receive(i,data,len(data),now)
                                else:lib.probe_direct_receive(i,data,len(data),socket.inet_aton(source[0])+struct.pack('<H',source[1]),now)
                        max_gap=max(max_gap,max(frame)-min(frame));assert max_gap<=25
                        time.sleep(.0002)
                    assert min(frame)>=600, (frame,waits)
                    assert relay_probes and (not direct or peer_packets)
                    if deferred:assert not any(waits)
                    if automatic:
                        assert len(set(hashes))==1 and checks==[6]*count
                        for i in range(count):
                            for seat in range(count):
                                reply=command(i,17,bytes([seat,0,16]))
                                assert reply[2]==0x80 and reply[6:]==('Player'+str(seat)).encode(),reply
                            reply=command(i,19)
                            assert reply[2]==0x80 and reply[3]==1 and not reply[13],reply
                            assert command(i,14)[2]==0x80
                    # Stop all simulation at frame 600. One console finishes
                    # its load later; metadata still uses actual TLS/UDP paths.
                    control_epoch=time.monotonic();control_base=now
                    def pump_control():
                        for i in range(count):
                            lib.probe_tick(i,now);p=buf(72);dst=buf(6)
                            if lib.probe_next(i,now,p):sockets[i].sendto(wire(p),('127.0.0.1',port))
                            for j in range(count):
                                if lib.probe_direct_next(i,j,now,p,dst):
                                    sockets[i].sendto(wire(p),(socket.inet_ntoa(dst.raw[:4]),struct.unpack('<H',dst.raw[4:])[0]))
                            for fn in (lib.probe_pacing_next,lib.probe_oob_next):
                                if fn(i,now,p,dst):
                                    sockets[i].sendto(wire(p),(socket.inet_ntoa(dst.raw[:4]),struct.unpack('<H',dst.raw[4:])[0]))
                            for _ in range(64):
                                try:data,source=sockets[i].recvfrom(100)
                                except BlockingIOError:break
                                if source==('127.0.0.1',port):lib.probe_receive(i,data,len(data),now)
                                else:lib.probe_direct_receive(i,data,len(data),socket.inet_aton(source[0])+struct.pack('<H',source[1]),now)
                    for op in (22,23):
                        done=[False]*count;waiting=[False]*count;phase_start=time.monotonic()
                        while not all(done) and time.monotonic()-phase_start<9:
                            now=control_base+int((time.monotonic()-control_epoch)*1000)
                            pump_control()
                            for i in range(count):
                                if done[i] or (op==22 and i==count-1 and time.monotonic()-phase_start<.3):continue
                                if waiting[i]:
                                    reply=buf(26);n=lib.probe_service(i,now,reply);reply=reply.raw[:n]
                                else:reply=command(i,op,b'\x2a' if op==22 else b'')
                                if not reply:assert deferred;waiting[i]=True;continue
                                waiting[i]=False
                                assert len(reply)==3 and reply[2] in (0,0x80),(op,i,reply)
                                if reply[2]==0x80:
                                    assert op!=22 or time.monotonic()-phase_start>=.3
                                    done[i]=True
                            time.sleep(.002)
                        assert all(done),(op,done)
                    for i in range(count):
                        assert command(i,3,b'\0\0')[2:]==bytes([0x10,9])
                        assert lib.probe_progress(i)==599
                    reports.append(dict(peers=count,direct=direct,deferred=deferred,automatic_delay=automatic,
                        delay=lib.probe_delay(0),names_verified=automatic,checks_submitted=checks,
                        barriers_verified=True,termination_verified=True,
                        frames=frame,waits=waits,max_gap=max_gap,
                        uart_ticks=tick_count,peer_progress_packets=peer_packets,relay_progress_packets=relay_probes))
                    for s in controls:
                        s.sendall(b'\x7a');read_record(s,b'UNCX',4);s.close()
                    for s in sockets:s.close()
                    time.sleep(2.1) # Room's existing retired-lease cleanup window.
                (ROOT/'build/endpoint-e2e.json').write_text(json.dumps(dict(status='passed',scenarios=reports),indent=2)+'\n')
                print('PASS: live Room pacing relay/direct, v4 EXCHANGE RUN/WAIT, exact pads for all seats, 600+ frames, two/four peers, independently paced lockstep clients')
                print(json.dumps(reports))
            finally:
                server.terminate()
                try:server.wait(timeout=3)
                except subprocess.TimeoutExpired:server.kill();server.wait()


if __name__=='__main__':main()
