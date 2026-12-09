"""Check C3 factory UART data and blank credentials without an SDK build."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

tool = Path(__file__).resolve().parents[1] / 'tools/c3_partition.py'
with tempfile.TemporaryDirectory() as temporary:
    out = Path(temporary)
    for name, size in (('factory_param', '4K'), ('client_key', '8K'), ('client_ca', '0x2000')):
        subprocess.check_call([sys.executable, str(tool), '--partition_name', name,
                               '--partition_size', size, '--outdir', str(out)])
    factory = (out / 'factory_param.bin').read_bytes()
    assert len(factory) == 4096 and factory[:3] == b'\xfc\xfc\x03'
    assert factory[5] == 0 and struct.unpack_from('<I', factory, 12)[0] == 9600
    assert factory[16:22] == bytes([21, 20, 255, 255, 255, 255])
    assert factory[56:88].rstrip(b'\0') == b'MINI-1'
    for name in ('client_key', 'client_ca'):
        assert (out / (name + '.bin')).read_bytes() == b'\xff' * 8192
print('PASS: C3 factory UART0, 9600 baud, GPIO21/20 and blank credential partitions')
