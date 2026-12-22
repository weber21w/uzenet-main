"""Verify saved ESP mutual TLS on boot without creating rooms or scores.

Credentials and the persistent emulator config must live outside the repository.
The report contains connection state and hashes, never private key material.
"""
import argparse,hashlib,json,os,re,shutil,socket,ssl,subprocess,time
from pathlib import Path
from emulator_api import Api
from stack_probe import StackProbe

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser()
p.add_argument('--emulator',type=Path,required=True)
p.add_argument('--config',type=Path,required=True)
p.add_argument('--out',type=Path,required=True)
p.add_argument('--build-dir',type=Path,default=ROOT/'default')
p.add_argument('--stack-guard',type=int,required=True,choices=range(16,129))
a=p.parse_args()
config=a.config.resolve();out=a.out.resolve();build=a.build_dir.resolve()
assert not config.is_relative_to(ROOT),'Live identity config belongs outside the repository'
settings=dict(re.findall(r'^([^#=\n]+)="([^"\n]*)"$',config.read_text(),re.M))
assert settings['EspAtTranslinkHost']=='uzenet.us' and settings['EspAtTranslinkPort']=='34567'
assert settings['EspAtTranslinkEnabled']=='1' and settings['EspAtTranslinkKind']=='3'
assert settings['EspAtFirmwareProfile']=='2' and settings['SslAuthMode0']=='3'
assert settings['SslSni0']=='uzenet.us'
slot=settings['SslPkiNum0'];ca_slot=settings['SslCaNum0']
paths=[Path(settings[name]).resolve() for name in (f'SslPkiCertPath{slot}',f'SslPkiKeyPath{slot}',f'SslCaPath{ca_slot}')]
for path in paths:
 assert not path.is_relative_to(ROOT) and not (path.stat().st_mode&0o077)
ctx=ssl.create_default_context(cafile=str(paths[2]));ctx.load_cert_chain(str(paths[0]),str(paths[1]))
with socket.create_connection(('uzenet.us',34567),timeout=10) as raw:
 with ctx.wrap_socket(raw,server_hostname='uzenet.us') as tls:
  tls.sendall(b'\x37');assert tls.recv(1)==b'\x38','Identity not authorized for LINK_PING'
  tls_version=tls.version()
rom=build/'JOUST78.UZE';elf=build/'native/JOUST78.elf'
symbols={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
out.mkdir(parents=True,exist_ok=False)
cart=out/'JOUST78.UZE';shutil.copy2(rom,cart)
boots=[]
for boot in range(2):
 with socket.socket() as listener:
  listener.bind(('127.0.0.1',0));api_port=listener.getsockname()[1]
 api=None
 with (out/f'boot{boot}.log').open('w') as log:
  process=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str(config),'--api-port',str(api_port),str(cart)],cwd=out,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
  try:
   for _ in range(150):
    try:api=Api(api_port,False);break
    except OSError:time.sleep(.1)
   assert api is not None,'Emulator API unavailable'
   probe=StackProbe(api,symbols,a.stack_guard)
   for fields in range(30,1801,30):
    api.frames(30);status=api.command('ESP_STATUS');link=status['links'][0]
    if link['state']==5 and status['user_input_mode']==2 and api.memory('SRAM',symbols['joust_native_prepare_stage'],1)[0] in (4,5):break
   else:raise AssertionError(('Saved SSL did not connect',link))
   assert link['open'] and link['type']&256 and link['host']=='uzenet.us' and link['port']==34567 and link['error']==0
   assert status['uart_overrun']==0 and status['uart_rx_error_flags']==0
   assert api.memory('SRAM',symbols['joust_network_phase'],1)==b'\0','Test must stay outside matchmaking'
   boots.append(dict(boot=boot,fields=fields,ssl_link=link,transparent_mode=True,uart_errors=0,network_phase=0,**probe.result()))
   api.command('QUIT');process.wait(timeout=10)
  finally:
   if process.poll() is None:process.terminate();process.wait(timeout=10)
   if api:api.sock.close()
   config.chmod(0o600)
report=dict(rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),emulator_sha256=hashlib.sha256(a.emulator.read_bytes()).hexdigest(),host='uzenet.us',port=34567,client_key_matches=True,server_and_hostname_verified=True,authorized_link_pong=True,tls_version=tls_version,saved_ssl_boots=boots,rooms_created=False,scores_submitted=False,credentials_outside_repository=True)
(out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
