"""Real TLS/UDP sockets with the portable client, endpoint-filter emulation,
selective blocked peer paths, a delayed relay and deterministic packet loss.
This is host correctness/route testing, not a claim about an Internet NAT.
"""
import ctypes as C
import json,os,pathlib,socket,ssl,struct,subprocess,tempfile,time,statistics
from test_relay_e2e import ROOT,ROOM,run,cert,read_record

def endpoint(a):return socket.inet_aton(a[0])+struct.pack('<H',a[1])
def unpack(a):return socket.inet_ntoa(a[:4]),struct.unpack('<H',a[4:6])[0]
def wire(b):return b.raw[:48+8*(b.raw[23]>>6)]
def main():
    with tempfile.TemporaryDirectory(prefix='un-direct-') as directory:
        tmp=pathlib.Path(directory);crt,key=cert(tmp,'localhost');devices=[cert(tmp,'direct'+str(i)) for i in range(4)]
        with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
        exe=tmp/'room';libfile=tmp/'client.so'
        run('cc','-std=gnu11','-O2','-Wall','-Wextra','-Werror','-pthread',f'-DPORT={port}',f'-DUDP_PORT={port}',
            '-DUZENET_TEST_IDENTITY_UID=1','-DUZENET_TEST_IDENTITY_PERMISSIONS=96',
            f'-DCERT_FILE="{crt}"',f'-DKEY_FILE="{key}"','-o',exe,ROOM/'uzenet-room-server.c',
            ROOT.parent/'uzenet-identity/uzenet-identity-client.c','-lssl','-lcrypto')
        run('cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared','-I'+str(ROOT/'include'),
            ROOT/'src/un_relay.c',ROOT/'src/un_client.c',ROOT/'src/un_direct.c',ROOT/'src/un_pace.c',ROOT/'src/un_oob.c',ROOT/'tests/relay_crypto.c',
            ROOT/'tests/client_harness.c','-lcrypto','-o',libfile)
        lib=C.CDLL(str(libfile));buf=C.create_string_buffer;server_address=('127.0.0.1',port)
        def tls(i):
            ctx=ssl.create_default_context(cafile=str(crt));ctx.check_hostname=False;ctx.load_cert_chain(*map(str,devices[i]))
            return ctx.wrap_socket(socket.create_connection(server_address,timeout=2),server_hostname='localhost')
        def udp():
            s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);s.bind(('127.0.0.1',0));s.setblocking(False);return s
        with (tmp/'room.log').open('w+') as log:
            server=subprocess.Popen([str(exe)],stdout=log,stderr=log,env={**os.environ,'UZENET_UN_RELAY_IPV4':'127.0.0.1'})
            try:
                for _ in range(100):
                    try:s=tls(0);s.close();break
                    except OSError:time.sleep(.03)
                else:raise AssertionError('Room startup failed')
                reports=[]
                scenarios=[('two_direct',[1,1],2,set()),('four_mixed',[1,1,1,1],1,{(0,2),(1,3)}),
                           ('two_multilocal',[2,2],1,set()),('relay_only',[1,1],2,{(0,1)})]
                scenarios += [(name+'_redundant',counts,width,blocked) for name,counts,width,blocked in scenarios]
                for name,counts,width,blocked in scenarios:
                    redundant=name.endswith('_redundant');relay_only=name.startswith('relay_only')
                    controls=[];sockets=[];tickets=[];total=sum(counts);count=len(counts);now=1000
                    for i,local in enumerate(counts):
                        cfg=b'DIRECT01'+struct.pack('<II',123,3000+len(reports))+bytes([local,total,width|(128 if redundant else 0)])
                        request=buf(25);assert lib.probe_begin(i,cfg,struct.pack('<I',50+i),now,request)
                        s=tls(i);controls.append(s);s.sendall(request.raw);ticket=read_record(s,b'UNCT',68)
                        assert ticket[4]==(7 if redundant else 6) and ticket[5]==0;assert lib.probe_ticket(i,ticket,now)
                        tickets.append(ticket);sockets.append(udp())
                    query=[0]*count;query_at=[0]*count;floor=[0]*count;sample_at={};latencies=[];delivered=[0]*count
                    offered={};outbound=set();pending=[];submitted=0;start=None;frames=160;flap_start=None;flap_end=None
                    rebind=False;rebound_at=None;direct_seen=False;fallback_seen=False;recovery_seen=False;received=0;sent=0;dropped=0
                    deadline=time.monotonic()+20
                    def pads(frame,mask):
                        p=bytearray(8)
                        for seat in range(total):
                            if mask&(1<<seat):p[seat*2:seat*2+2]=struct.pack('<H',(frame*31+seat*13+1)&(255 if width==1 else 65535))
                        return bytes(p)
                    def send_peer(i,packet,dst):
                        nonlocal sent,dropped
                        source=sockets[i].getsockname();destination=unpack(dst);outbound.add((source,destination))
                        targets={s.getsockname():j for j,s in enumerate(sockets)};j=targets.get(destination)
                        if j is None:return
                        pair=tuple(sorted((i,j)));temporary=flap_start is not None and flap_end is None and pair==(0,1)
                        # Endpoint-dependent inbound filtering: an outbound
                        # probe in the reverse direction must have opened it.
                        if pair in blocked or temporary or (destination,source) not in outbound:dropped+=1;return
                        sent+=1
                        if sent%17==0:dropped+=1;return
                        sockets[i].sendto(packet,destination)
                        if sent%29==0:sockets[i].sendto(packet,destination)
                    while (min(floor)<frames or (not relay_only and not recovery_seen)) and time.monotonic()<deadline:
                        now+=5;states=[lib.probe_state(i) for i in range(count)]
                        assert 5 not in states,[(i,lib.probe_error(i)) for i in range(count)]
                        if start is None and all(s==4 for s in states):start=now
                        # Query bounded TLS pair offers exactly as the ESP does.
                        for i,s in enumerate(controls):
                            if states[i] not in (3,4) or now-query_at[i]<(250 if now-1000<5000 else 2000):continue
                            query_at[i]=now;query[i]=(query[i]+1)&3
                            if query[i]==i:query[i]=(query[i]+1)&3
                            s.sendall(bytes([0x7b,query[i]]));offer=read_record(s,b'UNCP',68)
                            if not offer[5]:
                                assert lib.probe_offer(i,offer,now);offered[(i,query[i])]=offer[34:66]
                                if (query[i],i) in offered:assert offered[(i,query[i])]==offered[(query[i],i)]
                        masks=[lib.probe_direct_mask(i,now) for i in range(count)]
                        expected=[sum(1<<j for j in range(count) if j!=i and tuple(sorted((i,j))) not in blocked) for i in range(count)]
                        if not relay_only and masks==expected:direct_seen=True
                        if direct_seen and submitted>=70 and flap_start is None:flap_start=now
                        if flap_start is not None and flap_end is None:
                            if now-flap_start>=400 and not(masks[0]&2) and not(masks[1]&1):fallback_seen=True
                            if now-flap_start>=650:flap_end=now
                        if flap_end is not None and now-flap_end>100 and masks==expected:recovery_seen=True
                        if name.startswith('four_mixed') and recovery_seen and submitted>=110 and not rebind:
                            old=sockets[0];sockets[0]=udp();old.close();rebind=True;rebound_at=now;recovery_seen=False
                        if rebind and now-rebound_at>1200 and masks==expected:recovery_seen=True
                        retained=min(lib.probe_floor(i) for i in range(count))
                        if start is not None and all(s==4 for s in states) and submitted<frames and submitted-retained<40 and (now-start)*60>=submitted*1000:
                            for i,t in enumerate(tickets):assert lib.probe_submit(i,submitted,pads(submitted,t[23]))
                            sample_at[submitted]=now;submitted+=1
                        for i,u in enumerate(sockets):
                            if floor[i]<submitted:
                                values=buf(8);mask=lib.probe_fetch(i,floor[i],values)
                                if mask==(1<<total)-1:
                                    assert values.raw==pads(floor[i],mask)
                                    if 35<=floor[i]<65:latencies.append(now-sample_at[floor[i]])
                                    floor[i]+=1;assert lib.probe_release(i,floor[i])
                            packet=buf(72)
                            if lib.probe_next(i,now,packet):
                                for j in range(count):
                                    direct=buf(72);dest=buf(6)
                                    if lib.probe_direct_input(i,j,packet,now,direct,dest):send_peer(i,wire(direct),dest.raw)
                                u.sendto(wire(packet),server_address)
                            for j in range(count):
                                direct=buf(72);dest=buf(6)
                                if lib.probe_direct_next(i,j,now,direct,dest):send_peer(i,wire(direct),dest.raw)
                            while True:
                                try:data,source=u.recvfrom(256)
                                except BlockingIOError:break
                                received+=1
                                if received%23==0:dropped+=1;continue
                                pending.append((now+(60 if source==server_address else 5),i,data,source))
                        ready=[entry for entry in pending if entry[0]<=now];pending=[entry for entry in pending if entry[0]>now]
                        for _,i,data,source in ready:
                            if source==server_address:lib.probe_receive(i,data,len(data),now)
                            else:
                                accepted=lib.probe_direct_receive(i,data,len(data),endpoint(source),now)
                                if accepted and data[4]==0x42:delivered[i]+=1
                        time.sleep(.005)
                    assert min(floor)==frames,(name,floor,submitted)
                    if not relay_only:
                        assert direct_seen and fallback_seen and recovery_seen,(name,direct_seen,fallback_seen,recovery_seen,masks,expected)
                        assert all(delivered),delivered
                    else:assert not any(delivered) and not any(masks)
                    if name.startswith(('two_direct','two_multilocal')):assert min(latencies)<60,latencies
                    # Every pair key is separate, including in a four-player mesh.
                    unique=[value for (a,b),value in offered.items() if a<b]
                    assert len(unique)==len(set(unique))
                    for s in controls:s.sendall(b'\x7a');assert read_record(s,b'UNCX',4)==b'UNCX';s.close()
                    for s in sockets:s.close()
                    reports.append(dict(name=name,local_seats=counts,frames=frames,direct_inputs=delivered,
                        blocked_pairs=sorted(blocked),discarded_packets=dropped,route_flap_recovered=recovery_seen,
                        source_port_rebound=rebind,median_sample_to_complete_ms=statistics.median(latencies)))
                report=dict(status='passed',client_static_bytes=lib.probe_size(),scenarios=reports,
                    scope='real loopback TLS/UDP and portable client; simulated endpoint filtering, 60ms relay / 5ms peer delivery; not hardware or Internet NAT measurements')
                (ROOT/'build/direct-e2e.json').write_text(json.dumps(report,indent=2)+'\n')
                print('PASS: authenticated simultaneous punching, pair-specific keys, full/mixed/blocked routes, multi-local, selective relay fallback, route restoration and source-port change')
                print(json.dumps(report))
            finally:
                server.terminate()
                try:server.wait(timeout=3)
                except subprocess.TimeoutExpired:server.kill();server.wait()
if __name__=='__main__':main()
