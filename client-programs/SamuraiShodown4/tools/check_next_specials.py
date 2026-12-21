"""Native integration checks and provenance for the three new move sets."""
import hashlib,json,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
subprocess.run(['C:/mingw32/bin/gcc.exe','-std=c99','-Wall','-Wextra','-Werror','-O2','tools/test_next_specials.c','-o','build/test_next_specials.exe'],cwd=R,check=True)
r=subprocess.run([str(R/'build/test_next_specials.exe')],cwd=R,capture_output=True,text=True,timeout=30)
print(r.stdout+r.stderr);r.check_returncode()
paths=['tools/test_next_specials.c','fifo_display/game.c','fifo_display/game.h','fifo_display/interactions.h','fifo_display/interaction_data.h','fifo_display/sequence_moves.h','fifo_display/fighter_registry_data.h']
report=dict(passed=True,output=r.stdout.strip(),sha256={p:hashlib.sha256((R/p).read_bytes()).hexdigest() for p in paths})
(O/'next-special-native-checks.json').write_text(json.dumps(report,indent=2))
