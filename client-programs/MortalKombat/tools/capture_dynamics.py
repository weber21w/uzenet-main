"""Capture close throws and both contact/far special trajectories."""
import concurrent.futures,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1]
def run(f):
 for extra in ([],['--far']):subprocess.run([sys.executable,str(R/'tools/probe_dynamics.py'),f,*extra],cwd=R,check=True)
with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:list(pool.map(run,['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']))
