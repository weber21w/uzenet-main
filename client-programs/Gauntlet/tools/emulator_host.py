"""Launch the shared native CUzeBox binary without copying it into fixtures."""
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def executable():
    override = os.environ.get('CUZEBOX')
    if override:
        path = shutil.which(override)
        if path:
            return path
        raise FileNotFoundError(f'CUZEBOX executable not found: {override}')
    candidates = ([ROOT / 'default/cuzebox.exe'] if os.name == 'nt' else
                  [ROOT / 'default/cuzebox', ROOT.parents[2] / 'cuzebox-ex/cuzebox'])
    for path in candidates:
        if path.is_file():
            return str(path)
    path = shutil.which('cuzebox')
    if path:
        return path
    raise FileNotFoundError('Set CUZEBOX to the native CUzeBox executable')


def launch(rom, folder, log):
    options = {}
    if os.name == 'nt':
        startup = subprocess.STARTUPINFO()
        startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
        startup.wShowWindow = 0
        options['startupinfo'] = startup
    arguments = ['--headless', '--unthrottled'] if os.environ.get('CUZEBOX_HEADLESS') == '1' else []
    return subprocess.Popen([executable(), *arguments, str(rom)], cwd=folder,
                            stdout=log, stderr=log, **options)
