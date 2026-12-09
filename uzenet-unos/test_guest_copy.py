"""Exercise the actual private sparse-disk bootstrap without a desktop VM."""
from pathlib import Path
import hashlib,importlib.util,os,random,tempfile
spec=importlib.util.spec_from_file_location('unos_launch',Path(__file__).with_name('symbos')/'launch.py')
launch=importlib.util.module_from_spec(spec);spec.loader.exec_module(launch)

def digest(path):
    h=hashlib.sha256()
    with path.open('rb') as f:
        for data in iter(lambda:f.read(1024*1024),b''):h.update(data)
    return h.digest()

def run():
    with tempfile.TemporaryDirectory(prefix='unos-copy-') as directory:
        root=Path(directory);source=root/'master.img';dest=root/'private.img'
        random_data=random.Random(731).randbytes(1024*1024)
        with source.open('wb') as f:
            f.write(b'HEADER')
            f.seek(1024*1024-3);f.write(random_data)
            f.seek(7*1024*1024+17);f.write(random_data)
            f.truncate(24*1024*1024+123)
        source.chmod(0o444);expected=digest(source)
        launch.copy_disk(source,dest)
        assert dest.stat().st_size==source.stat().st_size and digest(dest)==expected
        assert dest.stat().st_mode&0o777==0o600
        assert dest.stat().st_blocks*512<8*1024*1024,'zero ranges were not sparse'
        with dest.open('r+b') as f:f.write(b'PRIVATE')
        assert digest(source)==expected,'private writes changed master'
        try:launch.copy_disk(source,dest)
        except FileExistsError:pass
        else:raise AssertionError('copy overwrote existing private disk')
        empty=root/'empty';empty.touch();launch.copy_disk(empty,root/'empty-copy')
        assert (root/'empty-copy').stat().st_size==0
    print('PASS: real bounded-cache disk copy: byte-exact, sparse, read-only master, writable private copy, exclusive destination, empty image')

if __name__=='__main__':run()
