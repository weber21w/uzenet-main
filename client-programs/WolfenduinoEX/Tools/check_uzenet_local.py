"""Run two cartridges against an isolated real Room TLS/UDP server under Linux/WSL."""
from pathlib import Path
import os, socket, subprocess, sys, tempfile, time

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT.parents[1]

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

with tempfile.TemporaryDirectory(prefix='wolf-local-') as directory:
    work=Path(directory)
    crt,key=certificate(work,'localhost')
    with socket.socket() as sock:
        sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    source=SOURCE/'uzenet-room/uzenet-room-server.c'
    (work/'room.c').write_text(source.read_text().replace('INADDR_ANY','htonl(INADDR_LOOPBACK)'))
    run('cc','-std=gnu11','-O2','-pthread',f'-DPORT={port}',f'-DUDP_PORT={port}',
        '-I'+str(source.parent),
        '-DSSL_get1_peer_certificate=SSL_get_peer_certificate',
        '-DUZENET_TEST_IDENTITY_UID=1','-DUZENET_TEST_IDENTITY_PERMISSIONS=96',
        f'-DCERT_FILE="{crt}"',f'-DKEY_FILE="{key}"',
        f'-DROOM_SVC_SOCK_PATH="{work / "room.sock"}"',
        f'-DROOM_STATUS_PATH="{work / "room-status.json"}"',
        work/'room.c',
        SOURCE/'uzenet-identity/uzenet-identity-client.c',
        SOURCE/'uzenet-audit/native.c',
        '-lssl','-lcrypto','-o',work/'room')
    for i in range(2):
        device_crt,device_key=certificate(work,'player'+str(i))
        profile=work/f'player-{i+1}';profile.mkdir()
        config=dict(EspAtTranslinkEnabled=1,EspAtTranslinkKind=3,
            EspAtTranslinkHost='localhost',EspAtTranslinkPort=port,EspAtFirmwareProfile=2,
            SslAuthMode0=3,SslPkiNum0=0,SslCaNum0=0,SslCaPath0=crt,
            SslPkiCertPath0=device_crt,SslPkiKeyPath0=device_key)
        (profile/'config.cfg').write_text(''.join(f'{k}="{v}"\n' for k,v in config.items()))
    output=ROOT/'build/adpcm/local-room.log'
    with output.open('w') as log:
        server=subprocess.Popen([str(work/'room')],stdout=log,stderr=log,
            env={**os.environ,'UZENET_UN_RELAY_IPV4':'127.0.0.1'})
        try:
            for _ in range(100):
                try:
                    with socket.create_connection(('127.0.0.1',port),timeout=.1):break
                except OSError:time.sleep(.05)
            else:raise RuntimeError('Local Room did not start')
            subprocess.run([sys.executable,str(ROOT/'Tools/check_link_emulator.py')],check=True,
                env={**os.environ,'WOLF_UZENET_TEST':'1','WOLF_UZENET_PROFILES':str(work),
                     'WOLF_UZENET_STAGGER':'1','WOLF_UZENET_BAUDS':'9600,115200',
                     'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'})
        finally:
            server.terminate();server.wait(timeout=10)
