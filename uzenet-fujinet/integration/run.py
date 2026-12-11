"""Run the local FujiNet game service in the foreground; Ctrl+C stops it."""
import argparse
import os
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument('--port', type=int, default=8088)
parser.add_argument('--game', choices=('fujitzee','battleship','5cardstud','fujirkle','texasholdem'), default='fujitzee')
args = parser.parse_args()
if not 1024 <= args.port <= 65535:
    parser.error('Use an unprivileged port between 1024 and 65535.')
binary = Path(__file__).resolve().parents[2]/'build/fujinet'/args.game/(args.game+'-local')
if not binary.is_file():
    raise SystemExit('Run fujinet/integration/prepare.py first.')
print(f'Local {args.game}: http://127.0.0.1:{args.port} (public lobby disabled)', flush=True)
process = subprocess.Popen([str(binary)], env={**os.environ, 'PORT':str(args.port), 'GO_PROD':'0'})
try:
    raise SystemExit(process.wait())
except KeyboardInterrupt:
    process.terminate()
    try:
        process.wait(timeout=5)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait()
