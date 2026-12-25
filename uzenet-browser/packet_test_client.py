"""Host endpoint adapter for testing the packet WebSocket with shared firmware."""
import asyncio
import hashlib
import hmac
import time
import json
from bridge import Endpoint, library


class PacketClient:
    def __init__(self, socket):
        self.socket = socket
        self.endpoint = Endpoint(library())
        self.queue = asyncio.Queue()
        self.epoch = time.monotonic()
        self.resetting = False
        self.reset_done = asyncio.Event()
        self.task = asyncio.create_task(self.run())

    def now(self): return int((time.monotonic()-self.epoch)*1000)
    async def send(self, data): self.endpoint.feed(data, self.now())
    async def reset(self):
        self.resetting = True
        self.reset_done.clear()
        await self.socket.send(b'\x03')
        await asyncio.wait_for(self.reset_done.wait(), 7)
    async def recv(self):
        value = await self.queue.get()
        if isinstance(value, BaseException): raise value
        return value
    async def close(self):
        self.task.cancel()
        await asyncio.gather(self.task, return_exceptions=True)
        self.endpoint.close()
        await self.socket.close()
    async def wait_closed(self): await self.socket.wait_closed()
    @property
    def close_code(self): return self.socket.close_code

    async def run(self):
        receiving = asyncio.create_task(self.socket.recv())
        try:
            while True:
                now = self.now()
                if receiving.done():
                    data = receiving.result()
                    if isinstance(data, str):
                        msg = json.loads(data)
                        if msg.get('status') in ('rtc_peer', 'rtc_signal'):
                            pass
                        else:
                            assert self.resetting and msg['status'] == 'reset'
                            self.endpoint.close()
                            self.endpoint = Endpoint(library())
                            while not self.queue.empty(): self.queue.get_nowait()
                            self.resetting = False
                            self.reset_done.set()
                    elif self.resetting: pass
                    elif data[0] == 1:
                        assert data[33:65] == bytes(32)
                        assert self.endpoint.ticket(data[1:], now)
                    else:
                        assert data[0] == 2 and data[-16:] == bytes(16)
                        p = data[1:-16]; domain = 13 if (p[0] & 0x08) else (7 if (p[0] & 0x04) else 1)
                        # The host .so uses OpenSSL; adapt the redacted gateway
                        # record to its all-zero test traffic key.
                        self.endpoint.receive(p+hmac.digest(bytes(32),bytes([domain])+p,hashlib.sha256)[:16], now)
                    receiving = asyncio.create_task(self.socket.recv())
                if self.resetting:
                    await asyncio.sleep(.002)
                    continue
                control = self.endpoint.output('browser_control')
                if control: await self.socket.send(b'\x01'+control)
                for kind in range(3):
                    packet = self.endpoint.output('browser_packet', kind, now)
                    if packet: await self.socket.send(b'\x02'+packet[:-16]+bytes(16))
                output = self.endpoint.output('browser_output', now)
                if output: await self.queue.put(output)
                await asyncio.sleep(.002)
        except asyncio.CancelledError:
            raise
        except Exception as exc:
            await self.queue.put(exc)
        finally:
            receiving.cancel()
            await asyncio.gather(receiving, return_exceptions=True)
