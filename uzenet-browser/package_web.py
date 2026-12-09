"""Package the built emulator with UzeNet controls and corresponding GPL source."""
from pathlib import Path
import hashlib
import json
import subprocess
import sys
import tarfile

ROOT=Path(__file__).resolve().parents[1]
source=Path(sys.argv[1]).resolve()
out=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else ROOT/'uzenet-site/try'
out.mkdir(parents=True,exist_ok=True)
build=source/'_obj_/emscripten'
revision=subprocess.check_output(['git','-C',str(source),'rev-parse','HEAD'],text=True).strip()
html=(build/'cuzebox.html').read_text()
html=html.replace('<title>CUzeboxEX</title>','<title>Play UzeNet — CUzeboxEX</title>')
html=html.replace('<header>','''<header>
<nav><a href="/">UzeNet home</a> · <a href="/account.html" target="_blank" rel="noopener">Account / sign in</a> · <a href="https://github.com/weber21w/cuzebox-ex">Emulator source</a> · <a href="source.tar.gz">This build’s source (GPLv3)</a></nav>
<h1>Play UzeNet</h1>
<p>Choose a game from the library or upload your own ROM, then connect online and select UzeNet in the game.<br>
Players need matching game builds. Sign in, or play as a guest when enabled. Uploaded ROMs stay in your browser.</p>
<div><label>Game library <select id="gameLibrary" disabled><option>Loading games…</option></select></label>
<button id="loadGame" disabled>Load selected game</button>
<span id="libraryStatus" role="status"></span></div>
<button id="online" disabled>Connect online</button>
<button id="guest" hidden disabled>Play as guest</button>
<div id="networkStatus" role="status">Offline. Choose a game or Radio, then connect online. Radio uses an automatic TLS connection.</div>
''')
html=html.replace('</html>','''<script src="chat.js?v=1"></script><script src="uzenet.js?v=chat-20261025"></script>
<script src="library.js?v=4"></script>
<script src="/presence.js?v=20261025-1"></script>
<script src="audio.js?v=1"></script>
<footer><p>Keyboard: arrows move · Enter starts · A/S/Q/W are B/A/Y/X · Shift keys are L/R · Tab selects (use Tab in Radio; Space also sends its play/pause key).<br>
Keep this tab visible during play. Use the emulator’s Input menu to change controller assignments.<br>
Browser matches use the server relay; direct UDP hole punching is available only to native/hardware clients.</p></footer>
</html>''')
html=html.replace('#status{','a{color:#9fdaff}h1{font-size:24px}p{line-height:1.5}#networkStatus{padding:8px}#status{')
(out/'index.html').write_text(html,encoding='utf-8',newline='\n')
for name in ('chat.js', 'uzenet.js', 'library.js', 'audio.js'):
    (out/name).write_bytes((ROOT/'uzenet-site/try'/name).read_bytes())
for name in ('cuzebox.js','cuzebox.wasm'):
    (out/name).write_bytes((build/name).read_bytes())
# Include complete tracked sources plus the precise overlay needed to rebuild.
tracked=subprocess.check_output(['git','-C',str(source),'ls-files','-z']).decode().split('\0')
with tarfile.open(out/'source.tar.gz','w:gz') as archive:
    for name in tracked+['browser_uart.inc','browser_endpoint.c','extras/cuzebox_speed.h','documentation/emulator-speed-hints.md','tools/test_web_speed.js','tools/test_speed_helper.py','tools/test_web_pointer.js','tools/test_web_controls.js','tests/gui/pointer_regression.c']:
        if name and (source/name).is_file(): archive.add(source/name,arcname='cuzebox-ex/'+name)
    archive.add(source/'browser_firmware',arcname='cuzebox-ex/browser_firmware')
    for path in sorted((ROOT/'uzenet-browser/bootloader5').rglob('*')):
        if path.is_file() and not any(part in ('obj','dep') for part in path.parts) and path.suffix not in ('.elf','.map','.lss'):
            archive.add(path,arcname='uzenet-browser/bootloader5/'+path.relative_to(ROOT/'uzenet-browser/bootloader5').as_posix())
    archive.add(source/'browser_profiles.inc',arcname='cuzebox-ex/browser_profiles.inc')
    for name in ('prepare_emulator.py','browser_uart.inc','browser_profiles.inc','browser_endpoint.c','package_web.py','speed_hints.patch','web_ui.patch','pointer_coords.patch','pointer_hit.patch','browser_controls.patch','README.md',
                 'packet_frontend.c','native_gateway.c','native_gateway.h','native_control.py','Makefile','install.sh'):
        archive.add(ROOT/'uzenet-browser'/name,arcname='uzenet-browser/'+name)
metadata={'upstream':'https://github.com/weber21w/cuzebox-ex','revision':revision,'emscripten':'6.0.12',
          'overlay':'uzenet-browser/browser_uart.inc',
          'features':['uzenet-uart-v4','loading-speed-hints-v1','web-ui-v2','pointer-coordinates-v1','browser-controls-v1','network-reset-cleanup-v1','local-uzenet-firmware-v1','bootloader5-chainload-v1','provisioned-at-bootstrap-v1','avr-uart-divider-timing-v1','radio-transparent-tls-v1','radio-config-profile-v1','radio-connected-restart-v1','uart-continuous-rx-timing-v1','independent-input-stream-v1','uart-triggered-network-send-v1'],
          'bootloader_sha256':hashlib.sha256((source/'Bootloader.hex').read_bytes()).hexdigest(),
          'sha256':{name:hashlib.sha256((out/name).read_bytes()).hexdigest() for name in ('cuzebox.js','cuzebox.wasm','source.tar.gz')}}
(out/'build.json').write_text(json.dumps(metadata,indent=2)+'\n')
print('Packaged CUzeboxEX',revision)
