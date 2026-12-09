"""Exercise the actual post-validation prompt and its progress-workspace lease."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
source=(root/'UNTool.c').read_text();a=source.index('static u8* confirm_verified_flash(');b=source.index('\n#ifndef ESP_CONSOLE_STANDALONE',a)
with tempfile.TemporaryDirectory() as directory:
 work=Path(directory);(work/'flash_confirmation.inc').write_text(source[a:b]);binary=work/'test'
 subprocess.run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-DSCREEN_TILES_V=24','-I'+str(root/'tests/fake'),'-I'+str(root),'-I'+directory,str(root/'tests/flash_confirmation_test.c'),'-o',str(binary)],check=True)
 subprocess.run([str(binary)],check=True)
