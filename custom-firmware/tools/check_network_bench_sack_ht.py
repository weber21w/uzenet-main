"""Exercise the exact retained follow-up controller and its SDK calls."""
from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='un-network-ht-') as d:
 exe=Path(d)/'sequence'
 subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(r/'include'),str(r/'tests/test_network_bench_sack_ht.c'),str(r/'src/un_rx_filter.c'),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
