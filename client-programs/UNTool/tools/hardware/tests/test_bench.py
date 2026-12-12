import ctypes
import hashlib
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from siglent_scope import Scope
from decode_uart import decode
from run_action import write_ihex


class UsbReply:
    def __init__(self, payload, wrong_tag=False):
        self.payload,self.wrong_tag = payload,wrong_tag
        self.chunks = []
        self.writes = []

    def write(self, endpoint, data, timeout):
        self.writes.append(bytes(data))
        tag = data[1]+int(self.wrong_tag)
        h = struct.pack('<BBBBIBBBB',2,tag,255-tag,0,len(self.payload),1,0,0,0)
        wire = h+self.payload+b'\0'*(-len(self.payload)%4)
        # Include zero-length packets both before the header and in its tail.
        self.chunks = [b'',wire[:64],b'',wire[64:]]
        return len(data)

    def read(self, endpoint, length, timeout):
        return self.chunks.pop(0)


class TransportTests(unittest.TestCase):
    @patch('siglent_scope.time.sleep',lambda _:None)
    def test_complete_reply_including_tail_and_zero_packets(self):
        s = Scope.__new__(Scope);s.tag=100;s.dev=UsbReply(b'x'*63)
        self.assertEqual(s.receive(4096),b'x'*63)
        self.assertEqual(len(s.dev.writes),1,'Zero packets must not start a second IN request')

    @patch('siglent_scope.time.sleep',lambda _:None)
    def test_reject_stale_reply(self):
        s = Scope.__new__(Scope);s.tag=100;s.dev=UsbReply(b'old',wrong_tag=True)
        with self.assertRaisesRegex(IOError,'header'):s.receive(4096)


class UartTests(unittest.TestCase):
    def test_supported_rates_and_binary_values(self):
        for baud in [9600,74880,115200,223460]:
            data=bytes(range(256));rate=2_000_000;bits=[1]*30
            for b in data:bits += [0]+[(b>>i)&1 for i in range(8)]+[1]
            bits += [1]*30
            t=np.arange(int(len(bits)*rate/baud))
            signal=np.array(bits,dtype=bool)[np.minimum((t*baud/rate).astype(int),len(bits)-1)]
            actual,_,_=decode(signal,baud,1/rate)
            self.assertEqual(actual,data,baud)


class MailboxTests(unittest.TestCase):
    def test_only_explicit_mailbox_pages_are_allocated(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'command.hex'
            write_ihex(p,[(0x700,b'UZBENCH\x04'),(0x710,bytes(0x70))])
            addresses=set()
            for line in p.read_text().splitlines():
                record=bytes.fromhex(line[1:])
                self.assertEqual(sum(record)&255,0)
                if record[3]==0:
                    start=int.from_bytes(record[1:3],'big')
                    addresses.update(range(start,start+record[0]))
            self.assertEqual(addresses,set(range(0x700,0x708))|set(range(0x710,0x780)))

    def test_partial_eeprom_pages_are_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            with self.assertRaises(ValueError):
                write_ihex(Path(d)/'bad.hex',[(0x7ff,b'\xa5')])


class DigestTests(unittest.TestCase):
    def test_streaming_matches_independent_host_digest(self):
        with tempfile.TemporaryDirectory() as d:
            library=Path(d)/'md5.so'
            subprocess.run(['cc','-shared','-fPIC','-O2','-Wall','-Werror',
                            str(ROOT/'avr/bench_md5.c'),'-o',str(library)],check=True)
            lib=ctypes.CDLL(str(library))
            for length in [0,1,3,55,56,63,64,65,127,128,4096,65535,1_000_000]:
                data=bytes((i*37+11)%256 for i in range(length))
                state=ctypes.create_string_buffer(256);out=ctypes.create_string_buffer(16)
                lib.bench_md5_init(state)
                for i in range(0,length,513):
                    chunk=data[i:i+513];lib.bench_md5_add(state,chunk,len(chunk))
                lib.bench_md5_end(state,out)
                self.assertEqual(out.raw,hashlib.md5(data).digest(),length)


if __name__=='__main__':unittest.main()

class EepromRestoreTests(unittest.TestCase):
    def test_failed_write_is_repaired_and_full_readback_required(self):
        import run_action
        wanted=bytes(i%251 for i in range(2048));memory=bytearray([255]*2048);writes=[]
        def fake_avr(args,log):
            op=args[args.index('-U')+1];_,mode,file,fmt=op.split(':')
            if mode=='r':Path(file).write_bytes(memory);return
            count=0
            for line in Path(file).read_text().splitlines():
                b=bytes.fromhex(line[1:])
                if b[3]==0:
                    start=int.from_bytes(b[1:3],'big');memory[start:start+b[0]]=b[4:4+b[0]];count+=b[0]
            writes.append(count)
            if len(writes)==1:
                memory[120]^=64
                raise subprocess.CalledProcessError(1,['fake-ISP'])
        with tempfile.TemporaryDirectory() as d:
            p=Path(d);source=p/'original.bin';source.write_bytes(wanted)
            with patch.object(run_action,'avr',fake_avr):
                result=run_action.restore_eeprom(source,p/'restore')
            self.assertTrue(result['verified']);self.assertEqual(bytes(memory),wanted)
            self.assertEqual(writes,[2048,8])
