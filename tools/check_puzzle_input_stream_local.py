"""Run two cartridges against an isolated real Room TLS/UDP server under Linux/WSL."""
from pathlib import Path
import os, shutil, socket, ssl, subprocess, sys, tempfile, time

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT

def run(*args):
    result=subprocess.run(list(map(str,args)), stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    if result.returncode:
        sys.stderr.buffer.write(result.stderr)
        result.check_returncode()

def certificate(work, name):
    crt, key = work/(name+'.crt'), work/(name+'.key')
    run('openssl','req','-x509','-newkey','rsa:2048','-nodes','-days','1',
        '-subj','/CN='+name,'-keyout',key,'-out',crt)
    return crt, key

def profiles(work, ca, port, prefix):
    for i in range(2):
        cert, key = certificate(work, prefix+'-player'+str(i))
        profile = work/f'player-{i+1}'
        profile.mkdir(exist_ok=True)
        config = dict(EspAtTranslinkEnabled=1, EspAtTranslinkKind=3,
            EspAtTranslinkHost='localhost', EspAtTranslinkPort=port, EspAtFirmwareProfile=2,
            SslAuthMode0=3, SslPkiNum0=0, SslCaNum0=0, SslCaPath0=ca,
            SslPkiCertPath0=cert, SslPkiKeyPath0=key)
        (profile/'config.cfg').write_text(''.join(f'{k}="{v}"\n' for k,v in config.items()))
    return cert, key

def check_tls_startup(port, ca, cert, key):
    context = ssl.create_default_context(cafile=str(ca))
    # TCP may connect before a scheduled client can send its ClientHello.
    with socket.create_connection(('127.0.0.1', port), timeout=3) as raw:
        time.sleep(.3)
        with context.wrap_socket(raw, server_hostname='localhost'):
            pass
    print('Delayed TLS ClientHello: passed', flush=True)
    with socket.create_connection(('127.0.0.1', port), timeout=3) as raw:
        incoming, outgoing = ssl.MemoryBIO(), ssl.MemoryBIO()
        tls = context.wrap_bio(incoming, outgoing, server_hostname='localhost')
        first = True
        while True:
            complete = False
            try:
                tls.do_handshake()
                complete = True
            except ssl.SSLWantReadError:
                pass
            data = outgoing.read()
            if data and first:
                raw.sendall(data[:1])
                time.sleep(.35)
                raw.sendall(data[1:])
                first = False
            elif data:
                raw.sendall(data)
            if complete:
                break
            data = raw.recv(16384)
            assert data, 'Room closed a fragmented TLS handshake'
            incoming.write(data)
    print('Fragmented TLS ClientHello: passed', flush=True)
    with socket.create_connection(('127.0.0.1', port), timeout=7) as silent:
        start = time.monotonic()
        with socket.create_connection(('127.0.0.1', port), timeout=3) as raw:
            with context.wrap_socket(raw, server_hostname='localhost'):
                pass
        assert time.monotonic() - start < 2, 'Silent client blocked another handshake'
        try:
            assert not silent.recv(1), 'Unexpected data before TLS'
        except ConnectionResetError:
            pass
        assert 4 <= time.monotonic() - start < 7, 'Handshake deadline not enforced'
    print('Concurrent handshake and silent-client deadline: passed', flush=True)
    with socket.create_connection(('127.0.0.1', port), timeout=3) as raw:
        raw.sendall(b'00000000')
        try:
            assert not raw.recv(1), 'Plaintext accepted on TLS-only Room'
        except ConnectionResetError:
            pass
    print('TLS-only policy: passed', flush=True)
    context.load_cert_chain(str(cert), str(key))
    for version in (ssl.TLSVersion.TLSv1_2, ssl.TLSVersion.TLSv1_3):
        context.minimum_version = context.maximum_version = version
        with socket.create_connection(('127.0.0.1', port), timeout=3) as raw:
            with context.wrap_socket(raw, server_hostname='localhost') as tls:
                tls.sendall(b'\x37')
                reply = b''
                while b'\x38' not in reply and len(reply) < 16:
                    part = tls.recv(16)
                    assert part, 'Room closed certificate-authenticated connection'
                    reply += part
                assert b'\x38' in reply, ('Missing authenticated PONG', reply)
    print('TLS 1.2/1.3 client-certificate login and ping: passed', flush=True)

with tempfile.TemporaryDirectory(prefix='puzzles-local-') as directory:
    work=Path(directory)
    crt,key=certificate(work,'localhost')
    with socket.socket() as sock:
        sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    source=SOURCE/'uzenet-room/uzenet-room-server.c'
    (work/'room.c').write_text(source.read_text().replace('INADDR_ANY','htonl(INADDR_LOOPBACK)')
        .replace('LOG_PID | LOG_NDELAY', 'LOG_PID | LOG_NDELAY | LOG_PERROR'))
    run('cc','-std=gnu11','-O2','-pthread','-Werror=implicit-function-declaration','-Werror=int-conversion',f'-DPORT={port}',f'-DUDP_PORT={port}',
        '-I'+str(source.parent),
        '-DUZENET_TEST_IDENTITY_UID=1','-DUZENET_TEST_IDENTITY_PERMISSIONS=96',
        f'-DCERT_FILE="{crt}"',f'-DKEY_FILE="{key}"',
        f'-DROOM_SVC_SOCK_PATH="{work / "room.sock"}"',
        f'-DROOM_STATUS_PATH="{work / "room-status.json"}"',
        work/'room.c',
        SOURCE/'uzenet-identity/uzenet-identity-client.c',
        SOURCE/'uzenet-audit/native.c',
        '-lssl','-lcrypto','-o',work/'room')
    device_crt,device_key=profiles(work,crt,port,'tls-check')
    output=ROOT/'build/puzzle-input-stream-room.log'
    output.parent.mkdir(exist_ok=True)
    with output.open('w') as log:
        server=subprocess.Popen([str(work/'room')],stdout=log,stderr=log,
            env={**os.environ,'UZENET_UN_RELAY_IPV4':'127.0.0.1'})
        try:
            print('Room listener',port,'pid',server.pid,flush=True)
            for _ in range(100):
                try:
                    with socket.create_connection(('127.0.0.1',port),timeout=.1):break
                except OSError:time.sleep(.05)
            else:raise RuntimeError('Local Room did not start')
            check_tls_startup(port, crt, device_crt, device_key)
            assert server.poll() is None, 'Room exited during TLS checks'
            if '--tls-only' not in sys.argv:
                for game in sys.argv[1:] or ['ColumnsUzenet','Megatris','Amoebax']:
                    # Terminated emulators leave a recoverable UDP lease until
                    # expiry. Independent game checks need independent devices.
                    profiles(work,crt,port,game)
                    subprocess.run([sys.executable,str(ROOT/'tools/check_puzzle_input_stream.py'),game],check=True,
                        env={**os.environ,'PUZZLE_PROFILES':str(work),'PUZZLE_ROOM_STATUS':str(work/'room-status.json'),
                             'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'})
                    assert server.poll() is None, 'Room exited during gameplay checks'
        finally:
            print('Room exit before cleanup:',server.poll(),flush=True)
            if (work/'room-status.json').exists():
                shutil.copyfile(work/'room-status.json',ROOT/'build/puzzle-room-final.json')
            server.terminate();server.wait(timeout=10)
