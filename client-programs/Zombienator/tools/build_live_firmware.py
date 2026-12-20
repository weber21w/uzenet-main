from pathlib import Path
import shutil,subprocess,zipfile
base=Path('/home/ubuntu/releases/zombienator-live-20261025');r=base/'physical-firmware';r.mkdir(exist_ok=True)
with zipfile.ZipFile(base/'live-physical-overlay.zip') as z:z.extractall(r)
old=Path('/home/ubuntu/releases/display-status-20261024/custom-firmware/upstream')
for name in ('esp-at','esp-at-1m'):
 dst=r/'upstream'/name
 if not dst.exists():shutil.copytree(old/name,dst,ignore=lambda p,n:['build'] if Path(p)==old/name else [])
 cmd=['/home/ubuntu/releases/rcf1-lobby-20261024/tools/python/bin/python',str(r/'tools/build_firmware.py'),'--checkout',str(dst),'--compiler-bin','/home/ubuntu/releases/rcf1-lobby-20261024/tools/xtensa-lx106-elf/bin','--jobs','2']
 if name.endswith('-1m'):cmd+=['--single-slot-1m']
 with (base/('physical-'+name+'.log')).open('w') as f:subprocess.run(cmd,stdout=f,stderr=subprocess.STDOUT,check=True)
print('Both ESP8266 profiles compiled. No devices flashed or firmware downloads changed.')
