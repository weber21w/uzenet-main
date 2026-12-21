"""Local CUzeBox development API, adapted from SpiRamTiles (GPL-3.0)."""
import json
import socket
import time
class Api:
    def __init__(self, port):
        self.sock = socket.create_connection(('127.0.0.1', port), timeout=2)
        self.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.sock.settimeout(10)
        self.stream = self.sock.makefile('rb')
        try:
            self.hello = json.loads(self.stream.readline())
        except Exception:
            self.close()
            raise
    def close(self):
        self.stream.close()
        self.sock.close()
    def command(self, text):
        self.sock.sendall((text+'\n').encode())
        result = json.loads(self.stream.readline())
        if not result.get('ok'):
            raise RuntimeError(f'{text}: {result}')
        return result
    def commands(self, texts):
        """Pipeline a bounded batch, draining every reply before the next batch."""
        self.sock.sendall(('\n'.join(texts)+'\n').encode())
        results = [json.loads(self.stream.readline()) for _ in texts]
        for text, result in zip(texts, results):
            if not result.get('ok'):
                raise RuntimeError(f'{text}: {result}')
        return results
    def frames(self, count):
        self.command(f'RUN_FRAMES {count}')
        end = time.monotonic()+40
        while time.monotonic()<end:
            state = self.command('GET_STATE')
            if state['paused'] and not state['run_frames_remaining']:
                return state
            time.sleep(.05)
        raise TimeoutError('RUN_FRAMES')
    def memory(self, region, address, size):
        result = bytearray()
        while len(result) < size:
            offsets = range(len(result), min(size, len(result)+8*128), 128)
            for part in self.commands([f'READ_MEM {region} {address+p} {min(128,size-p)}' for p in offsets]):
                if not part['values']:
                    raise RuntimeError('Empty memory read')
                result.extend(part['values'])
        return bytes(result)
    def screenshot(self, path):
        # SCREENSHOT uses texture dimensions against the raw pixel buffer in
        # this CUzeBox build. CAPTURE uses the actual pixel-buffer dimensions.
        info = self.command('SCREENSHOT_CAPTURE')
        data = bytearray()
        while len(data) < info['size']:
            offsets = range(len(data), min(info['size'], len(data)+3*4096), 4096)
            for part in self.commands([f'SCREENSHOT_READ {p} 4096' for p in offsets]):
                if not part['values']:
                    raise RuntimeError('Empty screenshot read')
                data.extend(part['values'])
        path.write_bytes(data)
        self.command('SCREENSHOT_CLEAR')
        return dict(path=str(path), width=info['width'], height=info['height'])


