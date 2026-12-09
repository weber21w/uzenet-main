"""Generate C3 factory UART parameters or an empty credential partition."""
import argparse
from pathlib import Path
import struct

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--partition_name', required=True)
parser.add_argument('--partition_size', required=True)
parser.add_argument('--outdir', type=Path, required=True)
parser.add_argument('--project_path')
args = parser.parse_args()
text = args.partition_size.upper()
size = int(text[:-1], 0) * 1024 if text.endswith('K') else int(text, 0)
data = bytearray(b'\xff' * size)
if args.partition_name == 'factory_param':
    data[:12] = bytes([0xfc, 0xfc, 3, 0xff, 78, 0, 1, 11]) + b'US\0\0'
    struct.pack_into('<I', data, 12, 9600)
    data[16:22] = bytes([21, 20, 255, 255, 255, 255])
    data[24:56] = b'PLATFORM_ESP32C3'.ljust(32, b'\0')
    data[56:88] = b'MINI-1'.ljust(32, b'\0')
elif not args.partition_name.endswith(('_cert', '_key', '_ca')):
    raise SystemExit('Unsupported generated partition: ' + args.partition_name)
args.outdir.mkdir(parents=True, exist_ok=True)
(args.outdir / (args.partition_name + '.bin')).write_bytes(data)
