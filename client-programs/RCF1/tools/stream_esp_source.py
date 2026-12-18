"""Stage the pinned SDK on the authorized build host without local temp space."""
from pathlib import Path
import subprocess,tarfile
R=Path(__file__).resolve().parents[1];U=R.parents[1]
base=U/'custom-firmware/upstream/esp-at'
dest='/home/ubuntu/releases/rcf1-lobby-20261024/source/uzenet-master/custom-firmware/upstream'
ssh=['ssh','-o','BatchMode=yes','-i','C:/Users/lwebe/.ssh/uzenet-lightsail-ohio-rsa','ubuntu@54.91.103.195']
p=subprocess.Popen(ssh+['mkdir -p '+dest+' && tar -xzf - -C '+dest],stdin=subprocess.PIPE)
def select(info):
    parts=Path(info.name).parts
    if any(v in ('build','__pycache__') for v in parts[1:]):return None
    return info
with tarfile.open(fileobj=p.stdin,mode='w|gz') as archive:archive.add(base,arcname='esp-at',filter=select)
p.stdin.close()
if p.wait():raise SystemExit('SDK staging failed')
print('Pinned ESP-AT/SDK staged; local build caches excluded')
