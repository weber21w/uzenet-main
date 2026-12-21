"""Archive source only; never include ROM/audio or provisioned credentials."""
from pathlib import Path
import zipfile
root = Path(__file__).resolve().parents[1]
out = root/'build/rollback-release/sfa2-source.zip'
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
    for folder in ['fifo_display', 'tools', 'audio_display', 'cache_display', 'display', 'spi_display', 'walk_display']:
        for p in (root/folder).rglob('*'):
            if p.is_file() and p.suffix.lower() in {'.c','.h','.s','.inc','.py','.js','.sh','.md','.json','.properties','.cfg'} and '__pycache__' not in p.parts:
                z.write(p, 'SFA2/'+p.relative_to(root).as_posix())
    for name in ['README.md', 'stage_config.json']:
        z.write(root/name, 'SFA2/'+name)
    fw = Path('C:/uzenet-master/custom-firmware')
    for folder in ['src', 'include', 'client']:
        for p in (fw/folder).rglob('*'):
            if p.is_file() and p.suffix.lower() in {'.c','.h','.s','.inc','.md'}:
                z.write(p, 'custom-firmware/'+p.relative_to(fw).as_posix())
    z.writestr('RELEASE.txt', 'SFA2 build 4 rollback source overlay. Requires the Uzebox kernel/toolchain, original game ROM and separately acquired music/SFX resources. Contains no game ROM, audio, Wi-Fi settings, or credentials. Tested AVR code SHA256: 33bb5809968dc654921c9bad7e2e23f34824e7224a2b970712d32ccd036566dc. Browser emulator full source is at https://uzenet.us/try/source.tar.gz .\n')
print(out, out.stat().st_size)
