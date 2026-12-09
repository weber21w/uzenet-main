"""Build with no AVR objects, AVR compiler, FFmpeg or source recordings."""
import json,os,shutil,subprocess,tempfile
from pathlib import Path
R=Path(__file__).resolve().parents[1];G=R.parent/'client-programs/DoomNew';F=R.parent/'custom-firmware'

def main():
    metadata=json.loads((G/'doom_native_build.json').read_text())
    with tempfile.TemporaryDirectory(prefix='doom-native-clean-') as name:
        base=Path(name);game=base/'client-programs/DoomNew';native=base/'uzenet-doom-bots'
        files=set(metadata['sources'])|{'doom_native_build.json'}
        files|={p.relative_to(G).as_posix() for p in (G/'tools').glob('*.py')}
        files|={p.relative_to(G).as_posix() for p in (G/'audio').glob('*.h')}
        for relative in files:
            target=game/relative;target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(G/relative,target)
        shutil.copytree(R,native,ignore=shutil.ignore_patterns('build','*.log','__pycache__'))
        for sub in ('include','src'):shutil.copytree(F/sub,base/'custom-firmware'/sub)
        path=base/'bin';path.mkdir()
        for command in ('cc','gcc','as','ld','make','mkdir','echo','python3'):
            location=shutil.which(command);assert location,command;(path/command).symlink_to(location)
        environment={**os.environ,'PATH':str(path),'MAKEFLAGS':''}
        result=subprocess.run([str(path/'make'),'-j2'],cwd=native,env=environment,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
        assert not result.returncode,result.stdout
        assert len(list((native/'build').glob('*.so')))==6
        changed=game/'DoomWireframe.c';changed.write_bytes(changed.read_bytes()+b'\n')
        result=subprocess.run([str(path/'python3'),'build.py'],cwd=native,env=environment,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
        assert result.returncode and 'Game source changed since the ROM was packed' in result.stdout,result.stdout
    print('PASS: all six maps build without AVR/FFmpeg/cached objects; source mismatch rejected')

if __name__=='__main__':main()
