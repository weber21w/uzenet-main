"""Exercise the actual exception-free NVS allocator, including heap exhaustion."""
from pathlib import Path
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='un-nothrow-') as directory:
    for optimized in (False,True):
        binary=Path(directory)/'allocator'
        flags=['-Os'] if optimized else ['-O0','-g','-fsanitize=undefined']
        subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-Werror',
            '-fno-exceptions','-fno-rtti','-fno-builtin',*flags,
            str(ROOT/'firmware/un_small_alloc.cpp'),str(ROOT/'tests/test_nothrow_alloc.cpp'),
            '-Wl,--wrap=malloc','-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)
print('PASS: actual NVS nothrow allocator: zero/scalar/array, constructors/destructors, exhaustion and recovery')
