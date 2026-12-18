from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1];source=(root/'UNTool.c').read_text();start=source.index('static void __attribute__((noinline)) wifi_connection_error(void){');end=source.index('\n}\n',source.rindex('static void setup_wifi(void){'))+3
with tempfile.TemporaryDirectory() as tmp:
 work=Path(tmp);(work/'wifi_setup_flow.inc').write_text(source[start:end]);binary=work/'wifi-setup-test'
 subprocess.run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-DSCREEN_TILES_V=24','-I'+str(root/'tests/fake'),'-I'+str(root),'-I'+tmp,str(root/'tests/wifi_setup_flow_test.c'),'-o',str(binary)],check=True)
 subprocess.run([str(binary)],check=True)
