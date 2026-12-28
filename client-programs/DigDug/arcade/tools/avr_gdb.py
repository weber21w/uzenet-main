"""Small native-Uzem GDB client for isolated AVR regression harnesses."""
from contextlib import contextmanager
from pathlib import Path
import os
import shutil
import socket
import subprocess
import tempfile
import time


class Client:
    def __init__(self, connection):
        self.connection = connection

    def receive(self, count):
        data = b''
        while len(data) < count:
            chunk = self.connection.recv(count - len(data))
            if not chunk:
                raise RuntimeError('Emulator closed the GDB connection')
            data += chunk
        return data

    def response(self):
        while self.receive(1) != b'$':
            pass
        data = b''
        while True:
            ch = self.receive(1)
            if ch == b'#':
                break
            data += ch
        assert int(self.receive(2), 16) == sum(data) % 256, 'Bad GDB checksum'
        self.connection.sendall(b'+')
        return data.decode()

    def command(self, value):
        data = value.encode()
        self.connection.sendall(b'$' + data + b'#' + f'{sum(data) % 256:02x}'.encode())
        reply = self.response()
        if reply.startswith('E'):
            raise RuntimeError(f'{value}: {reply}')
        return reply

    def read(self, address, length):
        data = bytearray()
        while len(data) < length:
            count = min(128, length - len(data))
            block = bytes.fromhex(self.command(f'm{address + len(data):x},{count:x}'))
            assert len(block) == count, 'Incomplete GDB memory read'
            data.extend(block)
        return bytes(data)

    def write(self, address, data):
        for offset in range(0, len(data), 128):
            block = data[offset:offset + 128]
            assert self.command(f'M{address + offset:x},{len(block):x}:{block.hex()}') == 'OK'

    def run_to(self, address):
        assert self.command(f'Z0,{address:x},2') == 'OK'
        try:
            stopped = self.command('c')
            assert stopped.startswith(('S05', 'T05')), stopped
            registers = bytes.fromhex(self.command('g'))
            assert int.from_bytes(registers[35:39], 'little') == address, 'Wrong breakpoint'
        finally:
            assert self.command(f'z0,{address:x},2') == 'OK'


@contextmanager
def emulator_session(emulator, rom):
    """Run and clean up only our own emulator, EEPROM and temporary files."""
    with tempfile.TemporaryDirectory(prefix='digdug-avr-') as directory:
        directory = Path(directory)
        # A Windows rsync can remove execute bits. Leave the supplied binary alone.
        executable = directory / 'uzem'
        shutil.copyfile(emulator, executable)
        executable.chmod(0o700)
        with socket.socket() as reserve:
            reserve.bind(('127.0.0.1', 0))
            port = reserve.getsockname()[1]
        with (directory / 'emulator.log').open('w') as log:
            process = subprocess.Popen(
                [str(executable), '--swrenderer', '--nosound', '--novsync',
                 '--eeprom', str(directory / 'eeprom.bin'), '--gdbserver',
                 '--port', str(port), str(Path(rom).resolve())], cwd=directory,
                env={**os.environ, 'SDL_VIDEODRIVER': 'dummy', 'SDL_AUDIODRIVER': 'dummy'},
                stdout=log, stderr=log)
            connection = None
            try:
                deadline = time.monotonic() + 10
                while True:
                    try:
                        connection = socket.create_connection(('127.0.0.1', port), timeout=1)
                        break
                    except OSError:
                        if process.poll() is not None or time.monotonic() > deadline:
                            raise RuntimeError((directory / 'emulator.log').read_text())
                        time.sleep(.05)
                connection.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                connection.settimeout(180)
                client = Client(connection)
                assert client.command('?').startswith(('S05', 'T05'))
                yield client
            finally:
                if connection is not None:
                    connection.close()
                process.terminate()
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
