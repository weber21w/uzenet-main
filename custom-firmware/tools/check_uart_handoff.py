from pathlib import Path
import subprocess,tempfile
R=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory()as t:
 out=Path(t)/'handoff'
 subprocess.run(['gcc','-O1','-g','-Wall','-Wextra','-Werror','-std=c11','-pthread','-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-pie','-no-pie','-I'+str(R/'tests/uart-handoff-stubs'),'-I'+str(R/'include'),str(R/'firmware/un_uart_handoff.c'),str(R/'tests/uart_handoff.c'),'-o',str(out)],check=True)
 subprocess.run([str(out)],check=True,timeout=20)
