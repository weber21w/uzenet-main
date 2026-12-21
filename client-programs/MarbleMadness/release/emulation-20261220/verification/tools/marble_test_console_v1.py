"""Read-only/debug emulator control with optional real peripheral configuration."""
import hashlib
import json
import os
import shutil
import socket
import subprocess
import time
from pathlib import Path

from marble_complete_console_v1 import Console as BaseConsole

ROOT = Path(__file__).resolve().parents[1]


class Console(BaseConsole):
    def __init__(self, out, game, *, configuration='', emulator=None):
        self.out = out
        self.proc = self.sock = self.stream = None
        self.sym = {p[2]: int(p[0], 16) & 65535 for line in subprocess.check_output(
            ['avr-nm', str(ROOT / game['elf'])], text=True).splitlines()
            if len(p := line.split()) == 3}
        self.card = out / 'sd'
        self.card.mkdir()
        shutil.copyfile(ROOT / game['rom'], self.card / 'MarbleMadness.uze')
        self.card.chmod(0o555)
        config = ('ResidentBootloader=1\nDisplayGameOnly=0\nSystemMessages=0\n'
                  'RenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\n'
                  'AudioMasterVolume=0\nSpiRamPagesMode=3\n' + configuration)
        (out / 'config.cfg').write_text(config)
        with socket.socket() as server:
            server.bind(('127.0.0.1', 0))
            port = server.getsockname()[1]
        exe = Path(emulator or os.environ.get('CUZEBOX', str(ROOT / 'build/marble-complete-v1-emulator/cuzebox')))
        self.emulator_sha256 = hashlib.sha256(exe.read_bytes()).hexdigest()
        self.log = (out / 'emulator.log').open('w')
        self.proc = subprocess.Popen([str(exe), '--headless', '--unthrottled', '--paused',
            '--config', str(out / 'config.cfg'), '--api-port', str(port),
            str(self.card / 'MarbleMadness.uze')], cwd=out,
            stdout=self.log, stderr=subprocess.STDOUT)
        for _ in range(150):
            try:
                self.sock = socket.create_connection(('127.0.0.1', port), timeout=5)
                break
            except OSError:
                assert self.proc.poll() is None
                time.sleep(.05)
        assert self.sock
        self.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.stream = self.sock.makefile('rwb')
        self.stream.readline()

    def frames(self, count):
        self.cmd(f'RUN_FRAMES {count}')
        deadline = time.monotonic() + 60
        while not self.cmd('GET_STATE')['paused']:
            assert time.monotonic() < deadline, 'Emulator frame timeout'
            time.sleep(.002)



def symbols(project, image):
    return {v[2]: int(v[0], 16) & 65535 for line in subprocess.check_output(
        ['avr-nm', str(project / 'build' / image / 'MarbleMadness.elf')], text=True).splitlines()
        if len(v := line.split()) == 3}
