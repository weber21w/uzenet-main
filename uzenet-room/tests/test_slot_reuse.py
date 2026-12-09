"""Local TLS fixtures only. Reproduce stale quiet mode across actual accepts."""
import json,socket,ssl,subprocess,tempfile,time
from pathlib import Path
import argparse
p=argparse.ArgumentParser();p.add_argument('source',type=Path,nargs='?',default=Path(__file__).resolve().parents[1]/'uzenet-room-server.c');a=p.parse_args();source=a.source.resolve()
with tempfile.TemporaryDirectory(prefix='room-reuse-') as name:
 d=Path(name);cert=d/'cert.pem';key=d/'key.pem'
 subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-keyout',str(key),'-out',str(cert),'-days','1','-subj','/CN=localhost'],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 exe=d/'server';status=d/'status.json'
 defs=[f'-DPORT={port}',f'-DCERT_FILE="{cert}"',f'-DKEY_FILE="{key}"',f'-DROOM_STATUS_PATH="{status}"',f'-DROOM_SVC_SOCK_PATH="{d}/svc.sock"','-DUZENET_TEST_IDENTITY_UID=42']
 subprocess.run(['gcc','-O2','-pthread',*defs,str(source),str(source.parent.parent/'uzenet-identity/uzenet-identity-client.c'),str(source.parent.parent/'uzenet-audit/native.c'),'-lssl','-lcrypto','-o',str(exe)],check=True)
 ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT);ctx.check_hostname=False;ctx.verify_mode=ssl.CERT_NONE;ctx.load_cert_chain(cert,key)
 with (d/'server.log').open('w') as log:
  proc=subprocess.Popen([str(exe)],stdout=log,stderr=log)
  def wait_empty():
   deadline=time.monotonic()+5
   while time.monotonic()<deadline:
    assert proc.poll() is None,'server exited'
    try:
     if json.loads(status.read_text())['summary']['clients']==0:return
    except (FileNotFoundError,json.JSONDecodeError):pass
    time.sleep(.05)
   raise AssertionError('slot not reclaimed')
  try:
   wait_empty()
   for i in range(5):
    with ctx.wrap_socket(socket.create_connection(('127.0.0.1',port),timeout=2),server_hostname='localhost') as c:
     c.settimeout(2);assert c.recv(4)==b'!M\0\0',f'no ready beacon after slot reuse {i}'
     c.sendall(b'\x7c');buf=b''
     while b'UNBT' not in buf:buf+=c.recv(128)
     c.settimeout(.4)
     try:extra=c.recv(16);assert not extra,'quiet control connection emitted bytes'
     except TimeoutError:pass
    wait_empty()
   with ctx.wrap_socket(socket.create_connection(('127.0.0.1',port),timeout=2),server_hostname='localhost') as c:
    c.settimeout(2);assert c.recv(4)==b'!M\0\0';c.sendall(b'\x7c');buf=b''
    while b'UNBT' not in buf:buf+=c.recv(128)
    # Cross the 60s transport limit with a healthy but application-silent peer.
    time.sleep(65);c.sendall(b'\x37');c.settimeout(2)
    assert c.recv(1)==b'8','healthy idle socket was expired'
   print('PASS: five real TLS quiet-mode slot reuses; healthy idle connection survives 65s')
  finally:
   proc.send_signal(2)
   try:proc.wait(timeout=5)
   except subprocess.TimeoutExpired:proc.kill();proc.wait()
