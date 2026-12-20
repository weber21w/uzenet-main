#!/usr/bin/env python3
"""Direct PC sender against a strict fake UART peer; no physical baud claim."""
from unittest.mock import patch
from send_uze import send_granted, wait_discovery, wait_greeting
from unfs_protocol import frame,completion_reply,DeviceDecoder,crc16


class Port:
    timeout=1
    baudrate=9600
    def __init__(self, request, bad=None):
        self.request=request;self.bad=bad;self.rx=bytearray();self.sent=[]
        self.parts=[request[:3]]+([request[3:-2]] if len(request)>5 else [])+[request[-2:]]
        self.step=-1
    def flush(self):pass
    def write(self, data):
        self.sent.append((self.baudrate,bytes(data)))
        if self.step==-1:
            assert self.baudrate==3579545 and data==b'\x11'
            self.rx.extend(bytes([self.bad]) if self.bad is not None else b'\x11');self.step=0
        elif self.step<len(self.parts):
            assert not self.rx and self.baudrate==3579545 and data==self.parts[self.step]
            self.step+=1
            self.rx.extend(b'\x11' if self.step<len(self.parts) else DeviceDecoder().feed(completion_reply(self.request)))
        else:
            assert not self.rx and self.baudrate==9600 and data==b'\x11'
            self.step+=1
        return len(data)
    def read(self,n):
        assert n==1
        b=bytes(self.rx[:n]);del self.rx[:n];return b


with patch('send_uze.time.sleep'):
    for n in (0,4,512,32768,61440):
        opcode=b'X' if n==0 else b'P' if n==4 else b'F'
        data=frame(opcode,bytes((i*37)&255 for i in range(n)))
        p=Port(data);send_granted(p,data)
        assert p.step==len(p.parts)+1 and p.baudrate==9600
    for bad in (0x15,0,0x55):
        data=frame(b'F',bytes(512));p=Port(data,bad)
        try:send_granted(p,data)
        except ValueError:pass
        else:raise AssertionError('bad grant accepted')
        assert len(p.sent)==1 and p.baudrate==9600
print('PC grant sender: five payload sizes and three bad grants; burst boundaries and baud restoration pass')

class Reads:
    timeout=1
    def __init__(self, data):self.data=bytearray(data);self.sent=[]
    def read(self, n):
        assert n==1
        b=bytes(self.data[:n]);del self.data[:n];return b
    def write(self, data):self.sent.append(data);return len(data)

p=Reads(b'\x1f\x00\x1e+++\x1d\x1eZ')
wait_discovery(p,raw=True)
assert p.data==b'Z' and p.sent==[b'UNFS']
for flags in range(256):
    body=bytes([flags])
    p=Reads(b'\x06'+body+crc16(body).to_bytes(2,'little'))
    assert wait_greeting(p,raw=True)==flags and not p.data
print('PC boot mode: raw discovery ignores entry/exit/+ in query bodies; all 256 raw greetings pass')
