"""Run production audio event scheduling with a mocked SPI bus and decoder."""
import hashlib,json,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
exe=R/'build/test_announcer.exe'
subprocess.run(['gcc','-std=c99','-O2','-fpack-struct=1','-Itools/audio_test','-Ibuild/audio-fifo','tools/test_announcer.c','-o',str(exe)],cwd=R,check=True)
p=subprocess.run([str(exe)],cwd=R,text=True,capture_output=True);print(p.stdout+p.stderr);p.check_returncode()
paths=['fifo_display/audio_stream.h','fifo_display/audio.c','fifo_display/voice_events.h','tools/test_announcer.c','build/audio-fifo/audio_assets.h']
report=dict(passed=True,output=p.stdout.strip(),sha256={n:hashlib.sha256((R/n).read_bytes()).hexdigest() for n in paths})
(O/'announcer-event-checks.json').write_text(json.dumps(report,indent=2))
