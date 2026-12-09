"""Feed deterministic WAV audio through the real server's FFmpeg sender."""
from pathlib import Path
import functools, http.server, subprocess, tempfile, threading, wave

root=Path(__file__).resolve().parents[1]
class Handler(http.server.SimpleHTTPRequestHandler):
    def log_message(self,*args):pass
    def handle(self):
        try:super().handle()
        except (BrokenPipeError,ConnectionResetError):pass

with tempfile.TemporaryDirectory(prefix='radio-source-pacing-') as folder:
    with wave.open(str(Path(folder)/'tone.wav'),'wb') as wav:
        wav.setnchannels(1);wav.setsampwidth(1);wav.setframerate(31469)
        wav.writeframes(bytes([128])*31469*1)
    server=http.server.ThreadingHTTPServer(('127.0.0.1',0),functools.partial(Handler,directory=folder))
    thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
    try:
        subprocess.run([str(root/'tests/test_source_diagnostics'),f'http://127.0.0.1:{server.server_port}/tone.wav'],check=True,timeout=20)
    finally:server.shutdown();server.server_close();thread.join()
