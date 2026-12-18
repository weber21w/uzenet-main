"""Rebuild the fully supplied host observation core, preserving the pinned binary."""
import argparse,hashlib,json,subprocess,tarfile
from pathlib import Path
parser=argparse.ArgumentParser();parser.add_argument('--extended',action='store_true');args=parser.parse_args()
R=Path(__file__).resolve().parents[1];V=R/'tools/vendor';tag='genesis-trace-extended' if args.extended else 'genesis-trace';meta=json.loads((V/(tag+'-build.json')).read_text());archive=V/meta['source_archive'];assert hashlib.sha256(archive.read_bytes()).hexdigest()==meta['source_archive_sha256']
target=R/'build'/(tag+'-rebuild');target.mkdir(parents=True,exist_ok=True)
with tarfile.open(archive) as tar:
 for member in tar.getmembers():
  p=Path(member.name);assert not p.is_absolute() and '..' not in p.parts and not member.issym() and not member.islnk()
 tar.extractall(target)
subprocess.run(['make','-f','Makefile.libretro','HOOK_CPU=1','-j4'],cwd=target,check=True)
result=target/'genesis_plus_gx_libretro.so';print('Rebuilt observation core:',result);print('SHA256:',hashlib.sha256(result.read_bytes()).hexdigest());print('Use MK_TRACE_CORE to select this rebuild when running probe_torpedo_scheduler.py.')
