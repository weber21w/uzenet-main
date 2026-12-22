"""Host menu policy checks with the real game core, with and without UzeNet."""
import os
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sources = [p for p in (ROOT / 'src').glob('*.c')
           if p.name not in ('main.c', 'frontend.c')]
with tempfile.TemporaryDirectory(prefix='joust-menu-') as directory:
    for name, network in (('joust_frontend_test', 0), ('joust_menu_online_test', 1)):
        executable = Path(directory) / name
        command = [os.environ.get('HOST_CC', 'cc'), '-std=c99', '-O2',
                   '-Wall', '-Wextra', '-Werror', f'-DWITH_UZENET={network}',
                   '-DJOUST_NATIVE_VIDEO=1', f'-I{ROOT}', f'-I{ROOT / "include"}',
                   str(ROOT / 'tests' / (name + '.c')), str(ROOT / 'joust_frontend.c'), str(ROOT / 'joust_local_scores.c'),
                   *map(str, sources), '-o', str(executable)]
        subprocess.run(command, check=True)
        subprocess.run([str(executable)], check=True)
