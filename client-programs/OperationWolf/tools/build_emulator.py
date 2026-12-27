"""Build a project-local CUzebox with TLS, without modifying its source tree."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
ROOT=Path(__file__).resolve().parents[1]
SOURCE=Path(os.environ.get('CUZEBOX_SOURCE',str(Path(os.environ.get('UZEBOX_ROOT',str(ROOT.parents[1])))/'tools/CUzeboxEX')))
OUT=Path(os.environ.get('CUZEBOX_OUTPUT',str(ROOT/'build/emulator')))

def main():
    OUT.mkdir(parents=True,exist_ok=True)
    # GNU Make's target lists cannot reliably contain the project's space.
    # Compile in an isolated space-free temporary output directory, then copy.
    with tempfile.TemporaryDirectory(prefix='opwolf-emulator-') as temp:
        work=Path(temp)
        command=['make','-C',str(SOURCE),'-j2','FLAG_OPENSSL=1','FLAG_REMOTE_ROMS=0',
                 'OBD='+str(work/'objects'),'OUT='+str(work/'cuzebox')]
        with (OUT/'build.log').open('w') as log:
            subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,check=True)
        shutil.copy2(work/'cuzebox',OUT/'cuzebox')
    record={'source':str(SOURCE),'flags':['FLAG_OPENSSL=1','FLAG_REMOTE_ROMS=0'],
            'sha256':hashlib.sha256((OUT/'cuzebox').read_bytes()).hexdigest()}
    (OUT/'build.json').write_text(json.dumps(record,indent=2)+'\n')
    print(OUT/'cuzebox')
if __name__=='__main__':main()
