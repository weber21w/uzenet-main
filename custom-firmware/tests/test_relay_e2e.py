"""Real Room/TLS/UDP sockets + the actual portable ESP client. No deployments.
Identity service alone uses Room's existing test hook; certificate binding,
TLS, HMAC, address challenge, history and retry code are production paths.
"""
import ctypes as C
import json,os,pathlib,socket,ssl,struct,subprocess,tempfile,time
from uv3_wire import PACKET_MAX,FROM_SERVER,ERROR,INPUT,FRAME,FETCH,is_input,record,seal,tag,wire
ROOT=pathlib.Path(__file__).resolve().parents[1]
ROOM=ROOT.parent/'uzenet-room'
def run(*args):
    args=list(map(str,args))
    if any(p.endswith('uzenet-room-server.c') for p in args):
        audit=str(ROOT.parent/'uzenet-audit/native.c')
        if audit not in args:args.append(audit)
    result=subprocess.run(args,stdout=subprocess.DEVNULL,stderr=subprocess.PIPE)
    if result.returncode:
        raise RuntimeError(result.stderr.decode(errors='replace'))
def save(name,report):
    (ROOT/'build').mkdir(exist_ok=True) # absent in a fresh checkout
    (ROOT/'build'/name).write_text(json.dumps(report,indent=2)+'\n')
def cert(base,name):
    crt=base/(name+'.crt');key=base/(name+'.key')
    run('openssl','req','-x509','-newkey','rsa:2048','-nodes','-keyout',key,'-out',crt,'-days','1','-subj','/CN='+name)
    return crt,key
def read_record(s,magic,n):
    s.settimeout(3);b=b''
    while magic not in b:
        x=s.recv(1);assert x,'TLS closed';b+=x
    b=b[b.index(magic):]
    while len(b)<n:
        x=s.recv(n-len(b));assert x;b+=x
    return b
def main():
    with tempfile.TemporaryDirectory(prefix='un-relay-') as name:
        tmp=pathlib.Path(name);servercert,serverkey=cert(tmp,'localhost');devices=[cert(tmp,'device'+str(i)) for i in range(5)]
        tcp=socket.socket();tcp.bind(('127.0.0.1',0));port=tcp.getsockname()[1];tcp.close()
        exe=tmp/'room';libpath=tmp/'client.so'
        run('cc','-std=gnu11','-O2','-Wall','-Wextra','-Werror','-pthread',f'-DPORT={port}',f'-DUDP_PORT={port}',
            '-DUZENET_TEST_IDENTITY_UID=1','-DUZENET_TEST_IDENTITY_PERMISSIONS=96',
            f'-DCERT_FILE="{servercert}"',f'-DKEY_FILE="{serverkey}"','-o',exe,ROOM/'uzenet-room-server.c',
            ROOT.parent/'uzenet-identity/uzenet-identity-client.c','-lssl','-lcrypto')
        run('cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared','-I'+str(ROOT/'include'),
            ROOT/'src/un_relay.c',ROOT/'src/un_client.c',ROOT/'src/un_direct.c',ROOT/'src/un_pace.c',ROOT/'src/un_oob.c',ROOT/'tests/relay_crypto.c',ROOT/'tests/client_harness.c','-lcrypto','-o',libpath)
        lib=C.CDLL(str(libpath));buf=C.create_string_buffer
        def connect(i=None):
            ctx=ssl.create_default_context(cafile=str(servercert));ctx.check_hostname=False
            if i is not None:ctx.load_cert_chain(*map(str,devices[i]))
            return ctx.wrap_socket(socket.create_connection(('127.0.0.1',port),timeout=2),server_hostname='localhost')
        with (tmp/'server.log').open('w+') as log:
            server=subprocess.Popen([str(exe)],stdout=log,stderr=log,env={**os.environ,'UZENET_UN_RELAY_IPV4':'127.0.0.1'})
            try:
                for _ in range(100):
                    try:s=connect(4);s.close();break
                    except OSError:time.sleep(.03)
                else:raise AssertionError('Room did not start')
                # A socket without a client certificate cannot acquire a key.
                cfg=b'SFA2TEST'+struct.pack('<II',1,111)+bytes([1,2,2])
                with connect() as s:
                    s.sendall(b'\x79\x06'+cfg+b'NOPE');denied=read_record(s,b'UNCT',68)
                    assert denied[5]==1 and denied[32:64]==bytes(32)
                results=[]
                for counts,width,redundant in (([1,1],2,False),([1,1,1,1],1,False),([2,2],1,False),
                                               ([1,1],2,True),([1,1,1,1],1,True),([2,2],1,True)):
                    tls=[];udp=[];tickets=[];total=sum(counts);roomcode=1000+len(results)
                    for i,count in enumerate(counts):
                        config=b'SFA2TEST'+struct.pack('<II',1,roomcode)+bytes([count,total,width|(128 if redundant else 0)])
                        request=buf(25);assert lib.probe_begin(i,config,struct.pack('<I',1234+i),100,request)
                        s=connect(i);tls.append(s);s.sendall(request.raw);t=read_record(s,b'UNCT',68);assert t[5]==0,t[5]
                        assert lib.probe_ticket(i,t,100);tickets.append(t)
                        # Same nonce/config is idempotent; seed/key/mask stable.
                        s.sendall(request.raw);again=read_record(s,b'UNCT',68);assert again[:64]==t[:64]
                        u=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);u.connect(('127.0.0.1',port));u.setblocking(False);udp.append(u)
                    assert len({t[10:18] for t in tickets})==1 and len({t[18:22] for t in tickets})==1
                    assert sum(t[23] for t in tickets)==(1<<total)-1
                    # A different rules digest must remain in another lobby.
                    with connect(4) as extra:
                        config=b'SFA2TEST'+struct.pack('<II',2,roomcode)+bytes([1,total,width])
                        extra.sendall(b'\x79\x06'+config+b'DIFF');isolated=read_record(extra,b'UNCT',68)
                        assert isolated[5]==0 and isolated[10:18]!=tickets[0][10:18]
                        extra.sendall(b'\x7a');assert read_record(extra,b'UNCX',4)==b'UNCX'
                    # Redundant and legacy profiles cannot accidentally match,
                    # even with identical game/rules/room and pad width.
                    with connect(4) as extra:
                        config=b'SFA2TEST'+struct.pack('<II',1,roomcode)+bytes([1,total,width|(0 if redundant else 128)])
                        extra.sendall(bytes([0x79,6 if redundant else 7])+config+b'FLAG')
                        isolated=read_record(extra,b'UNCT',68)
                        assert isolated[5]==0 and isolated[10:18]!=tickets[0][10:18]
                        extra.sendall(b'\x7a');assert read_record(extra,b'UNCX',4)==b'UNCX'
                    now=100;sent=0;received=0;start=None;submitted=0;floor=[0]*len(counts);dropped=0;tampered=False;reordered=None;rebound=False;tls_closed=False
                    frames=150;deadline=time.monotonic()+15
                    def pads(frame,mask):
                        values=bytearray(8)
                        for seat in range(total):
                            if mask&(1<<seat):
                                value=(frame*19+seat*41+7)&(255 if width==1 else 65535)
                                values[2*seat:2*seat+2]=struct.pack('<H',value)
                        return bytes(values)
                    while min(floor)<frames and time.monotonic()<deadline:
                        now+=5
                        states=[lib.probe_state(i) for i in range(len(counts))]
                        assert 5 not in states,[(i,lib.probe_error(i)) for i in range(len(counts))]
                        if all(s==4 for s in states) and start is None:start=now
                        if start is not None and not rebound and min(floor)>=40:
                            # Simulate a changed NAT source port. The existing
                            # match/history must survive a fresh return-path check.
                            if reordered and reordered[0] is udp[0]:reordered=None
                            old=udp[0];u=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
                            u.connect(('127.0.0.1',port));u.setblocking(False);udp[0]=u;old.close();rebound=True
                        if start is not None and not tls_closed and min(floor)>=70:
                            tls[0].close();tls[0]=None;tls_closed=True
                        retained=min(lib.probe_floor(i) for i in range(len(counts)))
                        if start is not None and all(s==4 for s in states) and submitted-retained<60 and submitted<frames and (now-start)*60>=submitted*1000:
                            for i,t in enumerate(tickets):assert lib.probe_submit(i,submitted,pads(submitted,t[23])),(i,submitted,lib.probe_floor(i),lib.probe_released(i))
                            submitted+=1
                        for i,u in enumerate(udp):
                            if start is not None and floor[i]<submitted:
                                values=buf(8);mask=lib.probe_fetch(i,floor[i],values)
                                if mask==(1<<total)-1:
                                    assert values.raw==pads(floor[i],mask)
                                    floor[i]+=1;assert lib.probe_release(i,floor[i])
                            p=buf(PACKET_MAX);n=lib.probe_next(i,now,p)
                            if n:
                                packet=wire(p,n)
                                sent+=1
                                # Deterministic loss, duplicate and reordered traffic.
                                if sent%9==0:dropped+=1
                                elif is_input(packet) and not tampered:
                                    bad=bytearray(packet);bad[-17]^=0x80;u.send(bad);tampered=True;dropped+=1
                                elif sent%23==0 and reordered is None:reordered=(u,packet)
                                else:
                                    u.send(packet)
                                    if sent%17==0:u.send(packet)
                                    if reordered:
                                        reordered[0].send(reordered[1]);reordered=None
                            while True:
                                try:data=u.recv(PACKET_MAX)
                                except BlockingIOError:break
                                received+=1
                                assert data[0]&15==FROM_SERVER and data[-16:]==tag(tickets[i][32:64],1,data[:-16])
                                if received%11==0:dropped+=1;continue
                                lib.probe_receive(i,data,len(data),now)
                        time.sleep(.005)
                    assert min(floor)==frames,(counts,floor,submitted)
                    # Confirm all actual inputs, despite discarded/tampered datagrams.
                    assert dropped>20 and tampered and rebound
                    # Deliberate valid-MAC abuse: seat ownership, immutability,
                    # replay, direction separation and source binding. Use an
                    # unused frame and high sequences after the normal run.
                    u=udp[0];t=tickets[0]
                    while True:
                        try:u.recv(PACKET_MAX)
                        except BlockingIOError:break
                    def response(kind,frame,timeout=.25):
                        until=time.monotonic()+timeout
                        while time.monotonic()<until:
                            try:data=u.recv(PACKET_MAX)
                            except BlockingIOError:time.sleep(.002);continue
                            got,body=record(data)
                            if got==kind and struct.unpack('<I',body[:4])[0]==frame:return body
                        return None
                    fetch=struct.pack('<I',frames)
                    def sample(mask,values):return fetch+bytes([mask,t[25]])+values
                    wrong=t[24]^t[23]
                    u.send(seal(t,INPUT,100000,sample(wrong,pads(frames,wrong))))
                    assert response(FRAME,frames) is None
                    original=pads(frames,t[23]);u.send(seal(t,INPUT,100001,sample(t[23],original)))
                    accepted=response(FRAME,frames);assert accepted and accepted[4]==t[23]
                    changed=bytearray(original);changed[0]^=1
                    u.send(seal(t,INPUT,100002,sample(t[23],changed)));error=response(ERROR,frames)
                    assert error and error[4]==2
                    u.send(seal(t,FETCH,100003,fetch));same=response(FRAME,frames)
                    assert same and same[6:14]==original
                    u.send(seal(t,FETCH,100003,fetch));assert response(FRAME,frames) is None
                    # Signed for the other direction, with and without saying so.
                    u.send(seal(t,FETCH,100004,fetch,packet_domain=1));assert response(FRAME,frames) is None
                    u.send(seal(t,FETCH,100004,fetch,flags=FROM_SERVER));assert response(FRAME,frames) is None
                    # A captured packet from the wrong endpoint must not burn
                    # its sequence and prevent delivery from the bound socket.
                    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as rogue:
                        packet=seal(t,FETCH,100005,fetch);rogue.sendto(packet,('127.0.0.1',port));time.sleep(.03)
                        u.send(packet);assert response(FRAME,frames) is not None
                    for s in tls:
                        if s is not None:s.sendall(b'\x7a');assert read_record(s,b'UNCX',4)==b'UNCX';s.close()
                    for u in udp:u.close()
                    results.append({'local_seats':counts,'input_bytes':width,'frames':frames,'discarded_packets':dropped,
                                    'client_datagrams':sent,'server_datagrams':received,'source_port_rebind':rebound,'control_tls_closed':tls_closed,
                                    'control_versions':[t[4] for t in tickets],
                                    'ownership_conflict_replay_direction_source_checks':True})
                report={'status':'passed','client_static_bytes':lib.probe_size(),'scenarios':results,
                        'scope':'real TLS/UDP loopback plus portable ESP client; Identity backend test hook; no hardware/NAT test'}
                save('relay-e2e.json',report)
                print('PASS: authenticated TLS tickets, certificate requirement, idempotence, compatibility isolation, 2/4 seats, multi-local, HMAC, loss/reordering/duplicate recovery, immutable inputs and explicit history release')
                print(json.dumps(report))
            finally:
                server.terminate()
                try:server.wait(timeout=3)
                except subprocess.TimeoutExpired:server.kill();server.wait()
                if server.returncode not in (0,-15):log.seek(0);print(log.read()[-5000:])
if __name__=='__main__':main()
