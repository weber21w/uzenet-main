import subprocess,sys
from capture_next_specials import R
roster=[('ryu',0),('ken',1),('sagat',11),('charlie',3),('chun-li',4),('gen',17),('guy',7),('dan',12),('m-bison',10),('birdie',8),('akuma',2),('zangief',16),('dhalsim',15),('adon',5),('rose',9),('sakura',13),('sodom',6),('rolento',14)]
for name,identity in roster:
 print(name,flush=True)
 with (R/f'build/alpha-{name}.log').open('w') as log:
  subprocess.run([sys.executable,'tools/capture_alpha_counters.py',name,str(identity)],cwd=R,stdout=log,stderr=subprocess.STDOUT,check=True)
