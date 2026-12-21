from pathlib import Path
import subprocess
for name,id in [('ryu',0),('ken',1),('sagat',11),('charlie',3),('chun-li',4),('gen',17),('guy',7),('dan',12),('m-bison',10)]:
 p=Path('build/reference-timing/vs-'+name);p.mkdir(exist_ok=True)
 subprocess.run(['build/capture-expanded.exe','assets/Street Fighter Alpha 2 (USA).sfc',str(p),'1760','1400',str(id),'0','--presentation'],check=True)
