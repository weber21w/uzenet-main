from pathlib import Path
import subprocess,tempfile,shutil,os
R=Path(__file__).resolve().parents[1];F=Path(os.environ.get('UZENET_FIRMWARE',str(R.parents[1]/'custom-firmware')))
with tempfile.TemporaryDirectory() as tmp:
 exe=Path(tmp)/'network'
 subprocess.run([shutil.which('gcc'),'-DRCP_NET_TRACE','-DRCP_NET_RECOVERY=0','-std=c99','-O2','-Wall','-Wextra','-Werror','-Wno-sign-compare','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Itools/nes_equiv/shim','-I.','-I'+str(F/'include'),'-I'+str(F/'client'),'tools/network_host_test.c','rcp_online.c','rcf1_netplay.c','rcp_series.c','rcp_results.c','car_physics.c','assets/track_surface.c',str(F/'client/un_minimal.c'),*[str(F/'src'/('un_'+n+'.c')) for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')],str(F/'tests/relay_crypto.c'),'-lcrypto','-o',str(exe)],cwd=R,check=True)
 subprocess.run([str(exe)],cwd=R,check=True)
