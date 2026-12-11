"""Local TLS/UDP Room, native bot process, state transfer and human takeover."""
import argparse,ctypes as C
import hashlib,json,os,shutil,socket,ssl,struct,subprocess,sys,tempfile,time
from pathlib import Path
R=Path(__file__).resolve().parents[1];F=R.parent/'custom-firmware';G=R.parent/'client-programs/DoomNew'
sys.path.insert(0,str(F/'tests'))
from test_relay_e2e import cert,read_record,run

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--map',default='E1M1',choices=('E1M1','MAP01','MAP07','MAP32','GDM03','DW501'))
    # --watch: start the bot service before any match exists. It keeps one
    # discovery connection open and must be told by Room when the match opens;
    # its own safety re-ask is a minute away, so a quick join proves the push.
    ap.add_argument('--watch',action='store_true');args=ap.parse_args()
    with tempfile.TemporaryDirectory(prefix='doom-native-network-') as directory:
        d=Path(directory);servercert,serverkey=cert(d,'localhost');botcert,botkey=cert(d,'doom-bot')
        humans=[cert(d,'human-'+str(i)) for i in range(2)]
        public=subprocess.check_output(['openssl','x509','-in',str(botcert),'-pubkey','-noout'])
        public=subprocess.check_output(['openssl','pkey','-pubin','-outform','DER'],input=public)
        pins=d/'pins';pins.write_text(hashlib.sha256(public).hexdigest()+'\n')
        bad=d/'mismatched.uze';bad.write_bytes(b'UZEBOX')
        rejected=subprocess.run([str(R/'build/uzenet-doom-bots'),'--server','localhost','--cert',str(botcert),'--key',str(botkey),
            '--ca',str(servercert),'--bundle',str(bad),'--modules',str(R/'build'),'--list'],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
        assert rejected.returncode and 'ROM does not match the native gameplay build' in rejected.stdout,rejected.stdout
        with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
        run('cc','-O2','-std=gnu11','-Wall','-Wextra','-Werror','-pthread',
            f'-DPORT={port}',f'-DUDP_PORT={port}','-DUZENET_TEST_IDENTITY_UID=1','-DUZENET_TEST_IDENTITY_PERMISSIONS=96',
            f'-DCERT_FILE="{servercert}"',f'-DKEY_FILE="{serverkey}"',R.parent/'uzenet-room/uzenet-room-server.c',
            R.parent/'uzenet-identity/uzenet-identity-client.c','-lssl','-lcrypto','-o',d/'room')
        run('cc','-O2','-std=gnu11','-fPIC','-shared','-I'+str(F/'include'),
            *[F/'src'/('un_'+n+'.c') for n in ('wire','relay','client','direct','pace','oob','game','endpoint','services')],
            F/'tests/relay_crypto.c',R/'tests/host_fixture.c','-lcrypto','-o',d/'host.so')
        lib=C.CDLL(str(d/'host.so'));buf=C.create_string_buffer
        games=[]
        for i in range(2):
            copy=d/f'game-{i}.so';shutil.copyfile(R/('build/'+args.map.lower()+'.so'),copy)
            game=C.CDLL(str(copy));game.doom_sim_init.argtypes=[C.c_char_p,C.c_uint16,C.c_uint8,C.c_uint8];games.append(game)
        config=buf(19);games[0].doom_sim_config(3,config)
        traces=d/'traces';traces.mkdir();clients=[];process=None;states={};bot_inputs=set();takeover=False
        def connect(i):
            ctx=ssl.create_default_context(cafile=str(servercert));ctx.load_cert_chain(*map(str,humans[i]))
            return ctx.wrap_socket(socket.create_connection(('127.0.0.1',port),timeout=2),server_hostname='localhost')
        def join(i):
            request=buf(25);now=int(time.monotonic()*1000)&0xffffffff
            assert lib.probe_begin(i,config.raw,struct.pack('<I',i+1),now,request)
            tls=connect(i);tls.sendall(request.raw);ticket=read_record(tls,b'UNCT',68);assert not ticket[5]
            assert lib.probe_ticket(i,ticket,now);lib.probe_game_reset(i);lib.probe_fixed_delay(i,2)
            udp=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);udp.bind(('127.0.0.1',0));udp.setblocking(False)
            game=games[i];assert game.doom_sim_init(str(G/'default/MEGADOOM.UZE').encode(),int.from_bytes(ticket[18:20],'little'),1,3)
            clients.append(dict(tls=tls,udp=udp,ticket=ticket,tag=0,stage='poll',offset=0,image=bytearray(),due=0,steps=0,lookup=0,lookup_at=0))
        def command(i,opcode,payload=b''):
            c=clients[i];c['tag']=(c['tag']+1)&255;reply=buf(26);data=bytes([c['tag'],opcode])+payload
            n=lib.probe_command(i,48,data,len(data),now,reply);assert n>=3
            v=reply.raw[:n];assert not(v[2]&0x30),(i,opcode,list(v));return v
        def packet_size(p):
            stride=16 if p[4] in (3,8,0x84,0x42) and (p[23]&63)>2 else 8
            return 40+stride*(1+(p[23]>>6))
        def destination(p):return (socket.inet_ntoa(p[:4]),int.from_bytes(p[4:6],'little'))
        def pump(i):
            c=clients[i];udp=c['udp']
            for _ in range(64):
                try:p,source=udp.recvfrom(100)
                except BlockingIOError:break
                if source[1]==port:lib.probe_receive(i,p,len(p),now)
                else:lib.probe_direct_receive(i,p,len(p),socket.inet_aton(source[0])+struct.pack('<H',source[1]),now)
            lib.probe_tick(i,now);p=buf(72);target=buf(6)
            if lib.probe_next(i,now,p):
                raw=p.raw[:packet_size(p.raw)];udp.sendto(raw,('127.0.0.1',port))
                for peer in range(4):
                    direct=buf(72)
                    if lib.probe_direct_input(i,peer,raw,now,direct,target):udp.sendto(direct.raw[:packet_size(direct.raw)],destination(target.raw))
            if lib.probe_pacing_next(i,now,p,target):udp.sendto(p.raw[:packet_size(p.raw)],destination(target.raw))
            if lib.probe_oob_next(i,now,p,target):udp.sendto(p.raw[:packet_size(p.raw)],destination(target.raw))
            for peer in range(4):
                if lib.probe_direct_next(i,peer,now,p,target):udp.sendto(p.raw[:packet_size(p.raw)],destination(target.raw))
            if now-c['lookup_at']>=200:
                c['lookup_at']=now;peer=c['lookup']%4;c['lookup']+=1
                if peer!=c['ticket'][22]:
                    c['tls'].sendall(bytes([0x7b,peer]));offer=read_record(c['tls'],b'UNCP',68)
                    if not offer[5]:assert lib.probe_offer(i,offer,now)
            assert lib.probe_state(i)!=5,('network failed',i,lib.probe_error(i))
        with (d/'server.log').open('w') as serverlog,(d/'bots.log').open('w') as botlog:
            server=subprocess.Popen([str(d/'room')],stdout=serverlog,stderr=serverlog,
                env={**os.environ,'UZENET_UN_RELAY_IPV4':'127.0.0.1','UZENET_DOOM_BOT_PINS':str(pins)})
            try:
                for _ in range(100):
                    try:s=connect(0);s.close();break
                    except OSError:time.sleep(.03)
                def start_bots(*extra):
                    return subprocess.Popen([str(R/'build/uzenet-doom-bots'),'--server','localhost','--port',str(port),
                        '--cert',str(botcert),'--key',str(botkey),'--ca',str(servercert),
                        '--bundle',str(G/'default/MEGADOOM.UZE'),'--modules',str(R/'build'),
                        '--trace-dir',str(traces),*extra],stdout=botlog,stderr=botlog,start_new_session=True)
                if args.watch:process=start_bots();time.sleep(2)  # idle discovery link, empty list
                join(0);start=time.monotonic();last_print=start;full_at=None;after_takeover=0
                while time.monotonic()-start<60:
                    now=int(time.monotonic()*1000)&0xffffffff
                    for i,c in enumerate(clients):
                        pump(i);game=games[i]
                        if c['stage']=='poll':
                            v=command(i,2)
                            if v[2]&128:c['stage']='play'
                        elif c['stage']=='join':
                            n=game.doom_sim_state(None,0)
                            if i==0 and c['offset']<n:
                                count=min(6,n-c['offset']);v=command(i,26,struct.pack('<H',c['offset'])+c['image'][c['offset']:c['offset']+count])
                                if v[2]&128:c['offset']+=count
                            elif i and c['offset']<n:
                                v=command(i,26,struct.pack('<H',c['offset']))
                                if v[2]&128:c['image'].extend(v[3:]);c['offset']+=len(v)-3
                            else:
                                v=command(i,26,b'\xff\xff'+struct.pack('<H',n))
                                if v[2]&128:
                                    if i:assert game.doom_sim_restore(bytes(c['image']),n,lib.probe_active_mask(i))
                                    c['stage']='play';c['due']=0
                                    print('committed',i,lib.probe_epoch(i),flush=True)
                        elif now>=c['due']:
                            f=game.doom_sim_frame();v=command(i,3,bytes([5 if f%40<20 else 9,8 if f%16>=8 else 0,0]))
                            if v[2]==8:
                                c['stage']='join';c['offset']=0;c['image']=bytearray()
                                if i==0:
                                    n=game.doom_sim_state(None,0);image=buf(n);game.doom_sim_state(image,n);c['image']=bytearray(image.raw)
                                print('joining',i,lib.probe_epoch(i),flush=True)
                            elif v[2]&128:
                                mask=lib.probe_active_mask(i);game.doom_sim_step(v[3:],mask);c['steps']+=1;c['due']=now+33
                                n=game.doom_sim_state(None,0);image=buf(n);game.doom_sim_state(image,n)
                                key=(lib.probe_epoch(i),lib.probe_endpoint_frame(i))
                                states.setdefault(key,{})[i]=image.raw
                                if i==0:
                                    for seat in (1,2,3):bot_inputs.add(v[3+seat*3:6+seat*3])
                                if len(clients)==2 and mask==15:after_takeover+=i==0
                    if process is None and clients[0]['steps']>=10:process=start_bots('--once')
                    if process and process.poll() is not None:raise AssertionError(('bots exited',process.returncode,(d/'bots.log').read_text()))
                    if lib.probe_active_mask(0)==15 and clients[0]['stage']=='play':
                        if full_at is None:
                            full_at=time.monotonic();print('all three bots active after %.1fs'%(full_at-start),flush=True)
                            if args.watch:assert full_at-start<15,('bots were not told about the match',full_at-start)
                        if not takeover and time.monotonic()-full_at>4:
                            join(1);takeover=True;assert clients[1]['ticket'][23]==8;print('human replaces bot in seat 4',flush=True)
                    if time.monotonic()-last_print>5:
                        last_print=time.monotonic();print('progress',[(c['stage'],c['steps'],lib.probe_active_mask(i)) for i,c in enumerate(clients)],flush=True)
                    if after_takeover>=100:break
                    time.sleep(.001)
                assert after_takeover>=100,('takeover did not finish',[(c['stage'],c['steps']) for c in clients],(d/'bots.log').read_text())
                clients[0]['tls'].sendall(b'\x7a');assert read_record(clients[0]['tls'],b'UNCX',4)==b'UNCX'
                if args.watch:
                    # The service keeps running after the match ends; stop it like systemd does.
                    time.sleep(2);os.killpg(process.pid,15)
                    log=(d/'bots.log').read_text()
                    assert 'connection lost' not in log and 'connection failed' not in log,log
                process.wait(timeout=10);assert process.returncode==0,(d/'bots.log').read_text()
                matched=0
                for path in traces.glob('*.bin'):
                    data=path.read_bytes();offset=0
                    while offset<len(data):
                        epoch,frame,size=struct.unpack_from('<HIH',data,offset);offset+=8
                        value=data[offset:offset+size];offset+=size
                        expected=states.get((epoch,frame),{})
                        for who,image in expected.items():assert image==value,('native state mismatch',epoch,frame,who,[(i,a,b) for i,(a,b) in enumerate(zip(image,value)) if a!=b][:12])
                        matched+=bool(expected)
                assert matched>=100,matched
                assert any(v and v[0] for v in bot_inputs)
                lines=(d/'bots.log').read_text()
                paths=[int(line.split('direct peers ')[1].split(',')[0],16) for line in lines.splitlines() if 'direct peers ' in line]
                assert paths and any(paths),'No UDP peer punch completed'
                result=dict(passed=True,map=args.map,matching_native_steps=matched,human_replaced_bot=True,
                    surviving_native_bots=True,after_takeover_steps=after_takeover,bot_input_patterns=len(bot_inputs))
                out=R/('build/network-'+args.map.lower()+'.json');out.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result),flush=True)
            except BaseException:
                print('BOT LOG\n'+(d/'bots.log').read_text(),flush=True)
                print('SERVER LOG\n'+(d/'server.log').read_text()[-3000:],flush=True);raise
            finally:
                for c in clients:c['tls'].close();c['udp'].close()
                if process and process.poll() is None:
                    os.killpg(process.pid,9);process.wait(timeout=3)
                server.terminate();server.wait(timeout=5)

if __name__=='__main__':main()
