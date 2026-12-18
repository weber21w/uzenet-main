"""Run proximity source captures independently for all seven fighters."""
import concurrent.futures,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1]
def run(f):
 subprocess.run([sys.executable,str(R/'tools/probe_close.py'),f],cwd=R,check=True)
 subprocess.run([sys.executable,str(R/'tools/probe_close_windows.py'),f],cwd=R,check=True)
with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:list(pool.map(run,['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']))
