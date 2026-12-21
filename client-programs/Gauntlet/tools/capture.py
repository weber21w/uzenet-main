"""Run the local FCEUX reference extractor in an isolated process."""
from pathlib import Path
import argparse
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--script',default='tools/capture_level.lua')
    parser.add_argument('--out',default='build/reference')
    parser.add_argument('--timeout',type=int,default=90)
    args=parser.parse_args()
    out = ROOT / args.out
    out.mkdir(parents=True, exist_ok=True)
    done = out / 'done.txt'
    done.unlink(missing_ok=True)
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = 0
    proc = subprocess.Popen([
        str(ROOT / 'assets/fceux64.exe'), '-lua',
        str(ROOT / args.script),
        str(ROOT / 'assets/Gauntlet (USA).nes')],
        cwd=ROOT / 'assets', startupinfo=startup)
    try:
        deadline = time.monotonic() + args.timeout
        while not done.exists():
            if proc.poll() is not None or time.monotonic() > deadline:
                raise RuntimeError(f'FCEUX capture failed, exit={proc.poll()}')
            time.sleep(.2)
        if done.read_text().startswith('ERROR:'):raise RuntimeError(done.read_text())
        print('Reference capture complete:', out)
    finally:
        if proc.poll() is None:
            proc.terminate()
        proc.wait()

if __name__ == '__main__':
    main()
