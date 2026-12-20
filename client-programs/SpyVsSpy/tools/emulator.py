"""Minimal standard-library client for the local CUzeBox debug API."""
import json
import socket
import subprocess
import shutil
import time
from pathlib import Path


class Emulator:
    def __init__(self, executable, rom, directory, filename="fixture.uze"):
        self.executable, self.rom = Path(executable).resolve(), Path(rom).resolve()
        self.directory = Path(directory).resolve()
        if Path(filename).name != filename:
            raise ValueError("Emulator ROM filename must be a basename")
        self.filename = filename

    def __enter__(self):
        if not self.rom.is_file():
            raise FileNotFoundError(self.rom)
        self.directory.mkdir(parents=True, exist_ok=True)
        # CUzeBox places persistent dumps beside its loaded image. Keep those
        # writes in this isolated test directory rather than the build folder.
        session_rom = self.directory / self.filename
        if self.rom != session_rom:
            shutil.copyfile(self.rom, session_rom)
        with socket.socket() as sock:
            sock.bind(("127.0.0.1", 0))
            port = sock.getsockname()[1]
        config = self.directory / "config.cfg"
        config.write_text("DisplayGameOnly=1\nSystemMessages=0\nFrameMerge=0\n")
        self.log = (self.directory / "emulator.log").open("w")
        self.process = subprocess.Popen([str(self.executable), "--headless", "--paused", "--unthrottled",
                                         "--api-port", str(port), "--config", str(config), str(session_rom)],
                                        cwd=self.directory, stdout=self.log, stderr=self.log)
        try:
            for _ in range(100):
                if self.process.poll() is not None:
                    raise RuntimeError("CUzeBox exited; inspect emulator.log")
                try:
                    self.socket = socket.create_connection(("127.0.0.1", port), timeout=.2)
                    break
                except OSError:
                    time.sleep(.05)
            else:
                raise TimeoutError("CUzeBox API startup")
            self.socket.settimeout(10)
            self.stream = self.socket.makefile("rwb")
            json.loads(self.stream.readline())
        except BaseException:
            self.process.terminate()
            self.process.wait(timeout=5)
            self.log.close()
            raise
        return self

    def command(self, text):
        self.stream.write(text.encode() + b"\n")
        self.stream.flush()
        result = json.loads(self.stream.readline())
        if not result.get("ok"):
            raise RuntimeError((text, result))
        return result

    def commands(self, requests):
        """Pipeline ordered independent requests while the target is paused.

        Keep below the API's receive/transmit capacities and drain every reply
        before raising, so a failed request cannot misalign the connection.
        Execution-control commands and dependent operations use command().
        """
        replies, pending, size = [], [], 0
        def flush():
            if not pending:
                return
            self.stream.write(b"".join(pending))
            self.stream.flush()
            batch = [json.loads(self.stream.readline()) for _ in pending]
            for request, result in zip(pending, batch):
                if not result.get("ok"):
                    raise RuntimeError((request.decode().strip(), result))
            replies.extend(batch)
            pending.clear()
        for request in requests:
            if "\n" in request:
                raise ValueError("API request must be one line")
            packet = request.encode()+b"\n"
            if len(packet) > 4096:
                raise ValueError("API request exceeds batch line limit")
            if pending and (len(pending) == 8 or size+len(packet) > 4096):
                flush()
                size = 0
            pending.append(packet)
            size += len(packet)
        flush()
        return replies

    def wait(self):
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline:
            state = self.command("GET_STATE")
            if state.get("paused") and not state.get("run_frames_remaining", 0):
                return state
            time.sleep(.01)
        raise TimeoutError("CUzeBox execution did not stop")

    def frames(self, count):
        self.command(f"RUN_FRAMES {count}")
        return self.wait()

    def memory(self, region, address, size):
        requests = [f"READ_MEM {region} {address+start} {min(256,size-start)}" for start in range(0, size, 256)]
        results = self.commands(requests)
        value = bytes(byte for result in results for byte in result["values"])
        if len(value) != size:
            raise ValueError("Truncated emulator memory read")
        return value

    def screenshot(self, path):
        info = self.command("SCREENSHOT_CAPTURE")
        value = bytearray()
        while len(value) < info["size"]:
            value.extend(self.command(f"SCREENSHOT_READ {len(value)} 4096")["values"])
        Path(path).write_bytes(value)
        return info

    def __exit__(self, *exc):
        try:
            self.command("QUIT")
        finally:
            self.stream.close()
            self.socket.close()
            try:
                self.process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.process.terminate()
                self.process.wait(timeout=5)
            self.log.close()
