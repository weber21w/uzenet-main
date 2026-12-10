"""Exercise universal feature transitions and failure paths without hardware."""
from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='un-feature-') as d:
 for sanitize in (False,True):
  flags=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if sanitize else ['-Os']
  for nano in (False,True):
   out=Path(d)/'policy'
   subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror',*flags,
     *(['-DCONFIG_UN_NANO=1'] if nano else []),'-I'+str(r/'include'),str(r/'src/un_rx_filter.c'),str(r/'tests/test_feature_policy.c'),'-o',str(out)],check=True)
   subprocess.run([str(out)],check=True)

  for ondemand in (0,1):
   out=Path(d)/'lwip-policy'
   subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror',*flags,
     '-DESP_LWIP_MLD6_TIMERS_ONDEMAND='+str(ondemand),str(r/'tests/test_lwip_feature_policy.c'),'-o',str(out)],check=True)
   subprocess.run([str(out)],check=True)
