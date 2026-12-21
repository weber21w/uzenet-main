"""Native integration checks and acquisition fixtures for the final five fighters."""
import hashlib,json,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
subprocess.run(['C:/mingw32/bin/gcc.exe','-std=c99','-Wall','-Wextra','-Werror','-O2','tools/test_final_roster.c','-o','build/test_final_roster.exe'],cwd=R,check=True)
r=subprocess.run([str(R/'build/test_final_roster.exe')],cwd=R,capture_output=True,text=True,timeout=30)
print('\n'.join(l for l in r.stdout.splitlines() if not l.startswith('ACQUIRE '))+r.stderr);r.check_returncode()
fixtures=[]
for line in r.stdout.splitlines():
 if line.startswith('ACQUIRE '):
  p=line.split();fixtures.append(dict(zip(('fighter','move','face','age','ax','ay','bx','by'),map(int,p[1:9])),combat=p[9]))
(O/'final-grab-fixtures.json').write_text(json.dumps(fixtures,indent=2))
paths=['tools/test_final_roster.c','tools/test_next_specials.c','fifo_display/game.c','fifo_display/game.h','fifo_display/interactions.h','fifo_display/interaction_data.h','fifo_display/sequence_moves.h','fifo_display/fighter_registry_data.h']
report=dict(passed=True,output=r.stdout.strip(),sha256={p:hashlib.sha256((R/p).read_bytes()).hexdigest() for p in paths})
(O/'final-roster-native-checks.json').write_text(json.dumps(report,indent=2))
