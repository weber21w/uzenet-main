"""Install the pinned Microchip compiler locally; no system changes required.

The distributed game still requires only its padded UZE. This tool is for
reproducing the development build on Linux x86_64.
"""
import argparse,hashlib,json,platform,shutil,subprocess,tarfile,tempfile,urllib.request
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
PACKAGE='avr8-gnu-toolchain-linux_x86_64'
URL='https://ww1.microchip.com/downloads/aemDocuments/documents/DEV/ProductDocuments/SoftwareTools/avr8-gnu-toolchain-4.0.0.52-linux.any.x86_64.tar.gz'
SHA256='cc8682bb15f26428597499bf6e120832624a25b1062034a49fe0c77e4731cd33'

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--archive',type=Path,help='Use an already downloaded official archive')
    options=parser.parse_args()
    if platform.system()!='Linux' or platform.machine() not in ('x86_64','amd64'):
        raise SystemExit('Use the official package for your host and set AVR_BIN to its bin directory.')
    base=ROOT/'build/toolchains';destination=base/PACKAGE;base.mkdir(parents=True,exist_ok=True)
    compiler=destination/'bin/avr-gcc'
    if compiler.exists():
        version=subprocess.check_output([compiler,'--version'],text=True).splitlines()[0]
        if '15.1.0' not in version:raise SystemExit('Existing local compiler is not the pinned version.')
        print(version);return
    archive=options.archive or base/'avr8-gnu-toolchain-4.0.0.52.tar.gz'
    if not archive.exists():
        partial=archive.with_suffix('.part')
        with urllib.request.urlopen(URL) as source,partial.open('wb') as target:shutil.copyfileobj(source,target)
        partial.replace(archive)
    digest=hashlib.sha256()
    with archive.open('rb') as source:
        for block in iter(lambda:source.read(1024*1024),b''):digest.update(block)
    if digest.hexdigest()!=SHA256:raise SystemExit('Toolchain archive checksum differs from the pinned release.')
    with tempfile.TemporaryDirectory(prefix='avr-stage-',dir=base) as tmp:
        with tarfile.open(archive) as source:source.extractall(tmp,filter='data')
        staged=Path(tmp)/PACKAGE
        if not (staged/'bin/avr-gcc').exists():raise SystemExit('Compiler is missing from the official archive.')
        staged.replace(destination)
    version=subprocess.check_output([compiler,'--version'],text=True).splitlines()[0]
    (destination/'port-toolchain.json').write_text(json.dumps(dict(source=URL,sha256=SHA256,version=version),indent=2)+'\n')
    print(version);print('Installed locally:',destination)

if __name__=='__main__':main()
