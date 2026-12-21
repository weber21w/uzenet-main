import hashlib,json,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
subprocess.run(['gcc','-std=c99','-Wall','-Wextra','-Werror','-O2','tools/test_combat_feedback.c','-o','build/test_combat_feedback.exe'],cwd=R,check=True)
r=subprocess.run([str(R/'build/test_combat_feedback.exe')],cwd=R,text=True,capture_output=True);print(r.stdout+r.stderr);r.check_returncode()
paths=['tools/test_combat_feedback.c','fifo_display/game.c','fifo_display/game.h','fifo_display/voice_events.h']
(O/'combat-feedback-native-checks.json').write_text(json.dumps(dict(passed=True,output=r.stdout.strip(),sha256={p:hashlib.sha256((R/p).read_bytes()).hexdigest() for p in paths}),indent=2))
