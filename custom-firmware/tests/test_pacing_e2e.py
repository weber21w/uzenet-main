"""Real Room TLS/UDP, actual UART TICK handler, and independently paced AVR models.
No hardware, deployment or Internet-latency claim. Each test uses fresh leases.
"""
import ctypes as C
import json, os, pathlib, socket, ssl, struct, subprocess, tempfile, time
from uv3_wire import DIRECT,PACKET_MAX,address,wire
from test_relay_e2e import ROOT, ROOM, run, cert, read_record,save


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
                ('wire', 'relay', 'client', 'direct', 'pace', 'oob', 'game')],
            ROOT/'tests/relay_crypto.c', ROOT/'tests/pacing_harness.c', '-lcrypto', '-o', libfile)
        lib = C.CDLL(str(libfile)); buf = C.create_string_buffer
        def control(i):
            ctx = ssl.create_default_context(cafile=str(crt)); ctx.check_hostname = False
            ctx.load_cert_chain(*map(str, devices[i]))
            return ctx.wrap_socket(socket.create_connection(('127.0.0.1',port),timeout=2),server_hostname='localhost')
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
                for count, direct in ((2,False),(4,True)):
                    controls=[]; sockets=[]; tickets=[]; now=1000
                    for i in range(count):
                        lib.probe_game_reset(i)
                        cfg=b'PACEGAME'+struct.pack('<II',1,8000+count)+bytes([1,count,0x82])
                        req=buf(25); assert lib.probe_begin(i,cfg,struct.pack('<I',i+10),now,req)
                        s=control(i);controls.append(s);s.sendall(req.raw)
                        ticket=read_record(s,b'UNCT',68);assert ticket[4]==7 and ticket[5]==0
                        assert lib.probe_ticket(i,ticket,now);tickets.append(ticket)
                        u=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);u.bind(('127.0.0.1',0));u.setblocking(False);sockets.append(u)
                    frame=[0]*count; attempts=[1000]*count; waits=[0]*count; started=False
                    deadline=time.monotonic()+30; max_gap=0; tick_count=0; peer_packets=0; relay_probes=0
                    while min(frame)<600 and time.monotonic()<deadline:
                        step=time.monotonic()
                        now+=2
                        assert all(lib.probe_state(i)!=5 for i in range(count)), [(i,lib.probe_error(i)) for i in range(count)]
                        if not started and all(lib.probe_state(i)==4 for i in range(count)):
                            started=True
                            for i in range(count):
                                reply=buf(26);assert lib.probe_command(i,0x22,bytes(5),5,now,reply)==7
                            if direct:
                                for i in range(count):
                                    for j in range(count):
                                        if i==j:continue
                                        controls[i].sendall(bytes([0x7b,j]));offer=read_record(controls[i],b'UNCP',68)
                                        assert offer[5]==0 and lib.probe_offer(i,offer,now)
                        for i in range(count):
                            if started and now>=attempts[i]:
                                # Deliberately magnify rate mismatch for a short socket test.
                                attempts[i]=now+(16 if i==0 else 18)
                                f=frame[i];mask=tickets[i][23];seat=(mask&-mask).bit_length()-1
                                value=(f*31+seat*13)&65535
                                payload=bytes([f&255,f&255,f&255])+struct.pack('<H',value)
                                reply=buf(26);n=lib.probe_command(i,0x14,payload,5,now,reply)
                                assert n==5+2*(count-1) and reply.raw[0]==0x94, (i,f,n,reply.raw[:n])
                                tick_count+=1
                                # Lockstep game: RUN permits timing; actual inputs still required.
                                if reply.raw[2]&0x80 and reply.raw[2]&15==(1<<count)-1:frame[i]+=1
                                else: waits[i]+=1
                            p=buf(PACKET_MAX);length=lib.probe_next(i,now,p)
                            if length:
                                for j in range(count):
                                    q=buf(PACKET_MAX);dst=buf(6);n=lib.probe_direct_input(i,j,p,now,q,dst)
                                    if n:sockets[i].sendto(wire(q,n),address(dst.raw))
                                sockets[i].sendto(wire(p,length),('127.0.0.1',port))
                            for j in range(count):
                                dst=buf(6);n=lib.probe_direct_next(i,j,now,p,dst)
                                if n:sockets[i].sendto(wire(p,n),address(dst.raw))
                            dst=buf(6);n=lib.probe_pacing_next(i,now,p,dst)
                            if n:
                                if p.raw[0]&DIRECT:peer_packets+=1
                                else:relay_probes+=1
                                sockets[i].sendto(wire(p,n),address(dst.raw))
                            for _ in range(64):
                                try:data,source=sockets[i].recvfrom(PACKET_MAX)
                                except BlockingIOError:break
                                if source==('127.0.0.1',port):lib.probe_receive(i,data,len(data),now)
                                else:lib.probe_direct_receive(i,data,len(data),socket.inet_aton(source[0])+struct.pack('<H',source[1]),now)
                        max_gap=max(max_gap,max(frame)-min(frame));assert max_gap<=25
                        # Room accepts 250 packets per real second from each player. At two
                        # game ms per real ms none are dropped; an idle computer would run
                        # seven, lose most of them and stall the match.
                        time.sleep(max(.0002,step+.001-time.monotonic()))
                    assert min(frame)>=600, (frame,waits)
                    assert relay_probes and (not direct or peer_packets)
                    reports.append(dict(peers=count,direct=direct,frames=frame,waits=waits,max_gap=max_gap,
                        uart_ticks=tick_count,peer_progress_packets=peer_packets,relay_progress_packets=relay_probes))
                    for s in controls:
                        s.sendall(b'\x7a');read_record(s,b'UNCX',4);s.close()
                    for s in sockets:s.close()
                    time.sleep(2.1) # Room's existing retired-lease cleanup window.
                save('pacing-e2e.json',dict(status='passed',scenarios=reports))
                print('PASS: live Room pacing relay/direct, actual UART RUN/WAIT, 600+ frames, two/four peers, independently paced lockstep clients')
                print(json.dumps(reports))
            finally:
                server.terminate()
                try:server.wait(timeout=3)
                except subprocess.TimeoutExpired:server.kill();server.wait()


if __name__=='__main__':main()
