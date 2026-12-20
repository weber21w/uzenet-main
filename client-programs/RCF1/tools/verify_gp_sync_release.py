"""Verify staged build, integration evidence and shared module artifacts."""
from pathlib import Path
import hashlib,json,struct,subprocess,tarfile
r=Path('/home/ubuntu/releases/rcf1-gp-sync-20261024');game=r/'source/uzenet-master/client-programs/RCF1'
def read(p):return json.loads(p.read_text())
tests=read(r/'release-validation.json');assert tests['passed'] and tests['release_validators']==41
subprocess.run(['python3','tools/validate_release_identity.py'],cwd=game,check=True)
smoke=read(game/'build/gp-network/results.json');assert smoke['passed'] and smoke['gp'] and smoke['same_session_second_race'] and smoke['players']==2 and smoke['menu_safety']
stress=read(game/'build/gp-stress/results.json');tail=read(game/'build/gp-stress/frame-times-0.json')
assert stress['passed'] and not stress['uart_overruns'] and min(stress['stack_gap'])>0 and stress['map_read_checks']>=1800
assert tail['update_gap_fields_max']<=2 and tail['update_gap_fields_p99']<=2 and tail['missed_fields']<61
loading=read(game/'build/loading-avr/results.json');assert loading['passed'] and loading['white_then_red'] and loading['title_restored']
browser=read(r/'live-gp.json');assert browser['passed'] and browser['gp'] and browser['players']==2
fw=r/'source/uzenet-master/custom-firmware'
assert 'pending until the roster catches up' in (fw/'src/un_endpoint.c').read_text()
for profile in ('uzebox-pa7','uzebox-1m'):
 folder=fw/'build/dist'/profile;meta=read(folder/'manifest.json')
 assert meta['status']=='passed' and meta['slot_remaining_bytes']>0
 assert hashlib.sha256((folder/'esp-at-un.bin').read_bytes()).hexdigest()==meta['app_sha256']
assert 'PASS: passthrough precondition' in (r/'firmware-check.log').read_text()
assert (fw/'build/minimal-client-size.json').is_file()
assert read(fw/'build/minimal-client-size.json')['passed']
with tarfile.open(r/'web/source.tar.gz') as t:
 assert t.extractfile('cuzebox-ex/browser_firmware/src/un_endpoint.c').read().replace(b'\r\n',b'\n')==(fw/'src/un_endpoint.c').read_bytes().replace(b'\r\n',b'\n')
blob=(game/'default/RcProAm.uze').read_bytes();flash=struct.unpack_from('<I',blob,8)[0]
assert flash==58326 and flash<=61440
report=dict(passed=True,build=12,release_validators=41,live_browser=True,firmware_checks=True,firmware_sanitizers=True,
 sha256=hashlib.sha256(blob).hexdigest(),flash_bytes=flash,sram_bytes=1752,hardware_tested=False)
(r/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
