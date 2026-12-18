"""WSL-only test host: real room server, isolated paths and synthetic identities.

Run with python3 under WSL; never installs or modifies the source server.
Only loopback listeners are permitted. Ctrl-C tears down the child server.
"""
from pathlib import Path
import socket, subprocess, tempfile, threading, shutil, re

source = Path('/mnt/c/uzenet-server-pass54/uzenet-room')
with tempfile.TemporaryDirectory(prefix='wolf-uzenet-') as tmp:
    root = Path(tmp)
    for name in ('uzenet-room-server.h', 'uzenet_compact_protocol.h'):
        shutil.copy2(source / name, root / name)
    shutil.copy2(source.parent / 'uzenet-identity/uzenet-identity-client.h', root / 'identity.h')
    code = (source / 'uzenet-room-server.c').read_text()
    code = code.replace('../uzenet-identity/uzenet-identity-client.h', 'identity.h')
    code = re.sub(r'(#define PORT\s+)2345', r'\g<1>34567', code)
    for old, new in [('/run/uzenet/identity.sock', str(root/'identity.sock')),
                     ('/run/uzenet/room.sock', str(root/'room.sock')),
                     ('/etc/uzenet/server.crt', str(root/'server.crt')),
                     ('/etc/uzenet/server.key', str(root/'server.key'))]:
        code = code.replace(old, new)
    code = code.replace('INADDR_ANY', 'htonl(INADDR_LOOPBACK)')
    code = code.replace('const int using_tls = (pr == 1 && peek == 0x16);',
        'const int using_tls = (pr == 1 && peek == 0x16); fprintf(stderr, "TLS detection: read=%d first=%02x\\n", pr, peek);')
    code = code.replace('int e = SSL_get_error(c->ssl, r);',
        'int e = SSL_get_error(c->ssl, r); if(!tls_retryable(e)) { fprintf(stderr,"TLS read failure e=%d errno=%d\\n", e, errno); ERR_print_errors_fp(stderr); }')
    (root/'server.c').write_text(code)
    subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-days','1',
                    '-subj','/CN=localhost','-keyout',str(root/'server.key'),
                    '-out',str(root/'server.crt')], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    subprocess.run(['gcc','-O2','-pthread','-o',str(root/'server'),str(root/'server.c'),'-lssl','-lcrypto'], check=True)
    identity = socket.socket(socket.AF_UNIX)
    identity.bind(str(root/'identity.sock')); identity.listen()
    def identities():
        while True:
            conn, _ = identity.accept()
            with conn:
                data = b''
                while len(data)<8:
                    part = conn.recv(8-len(data))
                    if not part: break
                    data += part
                uid = {b'00000001':1, b'00000002':2}.get(data, 65535)
                conn.sendall(uid.to_bytes(2,'big'))
    threading.Thread(target=identities,daemon=True).start()
    child = subprocess.Popen([str(root/'server')])
    print('Local UzeNet room ready on loopback:34567 (test identities only)',flush=True)
    try: child.wait()
    finally:
        child.terminate(); child.wait(timeout=5); identity.close()
