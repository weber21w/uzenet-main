"""Reject incompatible flags or stale embedded assets in the native baseline."""
from pathlib import Path
import argparse,hashlib,json
root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser()
parser.add_argument('--configuration',required=True)
parser.add_argument('--mcu',default='atmega644')
parser.add_argument('--kernel',default='../kernel')
args=parser.parse_args()
data=json.loads((root/'assembly/BASELINE.json').read_text())
assert args.mcu=='atmega644' and args.kernel=='../kernel', 'Native production assembly requires the ATmega644 and the private kernel'
assert args.configuration.split()==data['configuration'].split(), 'Assembly profile mismatch: use JNB_ALL_ASM=0 for C reference/other configurations, or migrate the requested configuration explicitly'
for name,expected in data['resource_inputs'].items():
    assert hashlib.sha256((root/name).read_bytes()).hexdigest()==expected, 'Embedded assembly asset/layout changed: '+name+'; update assembly and its provenance before building'
for name in data['units']:
    source=(root/'assembly'/(name+'.s')).read_text()
    assert '.gnu.lto_' not in source, 'LTO bytecode is not native assembly'
arena_manifest=root/'assembly/ARENA_NET.json'
if arena_manifest.exists():
    arena=json.loads(arena_manifest.read_text())
    assert hashlib.sha256((root/'JnbUzeNet.c').read_bytes()).hexdigest()==arena['reference_sha256'], 'Arena transport reference changed; explicitly update its native import'
    assert hashlib.sha256((root/'assembly/arena_net.s').read_bytes()).hexdigest()==arena['native_sha256'], 'Arena transport native/provenance mismatch'
    assert '.gnu.lto_' not in (root/'assembly/arena_net.s').read_text()
print('PASS native assembly profile and embedded asset/layout provenance')
