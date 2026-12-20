"""Real enrollment TLS and API recipient consent using disposable fake bundles."""
from pathlib import Path
import importlib.util,os,socket,ssl,subprocess,threading
from unittest.mock import patch
from test_accounts import fixture,request,terms,Factory,NewAccounts,ROOT
from enroll_protocol import pack_success,unpack_response

case=NewAccounts();case.setUp()
try:
 root=case.root
 subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-keyout',str(root/'key.pem'),'-out',str(root/'cert.pem'),'-subj','/CN=localhost','-days','1'],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 settings={'UZENET_DB_PATH':str(root/'accounts.db'),'UZENET_DEVICE_PEPPER':'p'*40,'UZENET_SCRYPT_N':'1024','UZENET_ENROLL_BUNDLE_DIR':str(root),'UZENET_ENROLL_HOST':'127.0.0.1'}
 with patch.dict(os.environ,settings):
  spec=importlib.util.spec_from_file_location('fixture_enrollment',ROOT/'staged/api/uzenet-enroll-server.py');module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
 class Bundles(Factory):
  def __call__(self,name,recovery):
   result=super().__call__(name,recovery);(root/result[0]).write_bytes(pack_success(name,recovery,b'fixture-only-not-a-certificate'));return result
  def _path(self,name):return root/name
 f=Bundles();module.FACTORY=f;module.STORE=case.app.store
 context=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);context.load_cert_chain(root/'cert.pem',root/'key.pem')
 server=module.TLSServer(('127.0.0.1',0),module.Handler,context);thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
 try:
  code=case.invitation()
  def enroll():
   client=ssl.create_default_context(cafile=str(root/'cert.pem'))
   with socket.create_connection(server.server_address,timeout=3) as raw:
    with client.wrap_socket(raw,server_hostname='localhost') as wire:
     wire.sendall(('UZENROLL2 '+code+'\n').encode());data=b''
     while chunk:=wire.recv(8192):data+=chunk
     return data
  denied=unpack_response(enroll());assert denied['status']!=0 and terms.CONSOLE_URL.upper() in denied['message'];assert f.calls==0
  status,result=case.approve(code);assert status==200,result
  accepted=enroll();assert unpack_response(accepted)['status']==0 and f.calls==1
  assert enroll()==accepted and f.calls==1
  assert case.count('account_agreements')==1
  print('PASS: real enrollment TLS refuses new account before consent, accepts after recipient approval, and safely retries')
 finally:server.shutdown();server.server_close();thread.join()
finally:case.tearDown()
