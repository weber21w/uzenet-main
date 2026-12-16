#!/usr/bin/env python3
"""Unmodified installed Magic Wormhole wire output versus the SPI-backed C port."""
import ctypes as C
import hashlib
import io
import os
import shlex
import json
from pathlib import Path
import subprocess
import sys
import tempfile

if Path('/usr/lib/python3/dist-packages/wormhole').exists():
    sys.path.insert(0, '/usr/lib/python3/dist-packages')
from twisted.internet import defer, task
from twisted.protocols.basic import FileSender
from wormhole.transit import Connection, TransitSender, DirectTCPV1Hint
from wormhole.util import HKDF, dict_to_bytes
from wormhole._key import derive_phase_key
from nacl.secret import SecretBox

ROOT=Path(__file__).resolve().parents[1]
U=C.c_uint8
READ=C.CFUNCTYPE(C.c_int,C.c_void_p,C.POINTER(U),C.c_size_t,C.POINTER(C.c_size_t))
WRITE=C.CFUNCTYPE(C.c_int,C.c_void_p,C.POINTER(U),C.c_size_t)
def array(b):return (U*len(b)).from_buffer_copy(b)

def check(lib, hints):
    master=bytes(range(32));key=HKDF(master,32,CTXinfo=b'lothar.com/wormhole/text-or-file-xfer/transit-key')
    lib.test_mailbox.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_void_p,C.c_size_t,C.POINTER(C.c_size_t)]
    lib.test_websocket.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t,C.POINTER(C.c_size_t)]
    lib.test_receive_file.argtypes=[C.c_void_p,C.c_void_p,C.c_size_t,C.c_uint32,WRITE]
    lib.test_send_file.argtypes=[C.c_void_p,C.c_void_p,C.c_size_t,C.c_uint32,READ]
    lib.test_output.argtypes=[C.c_void_p,C.c_size_t];lib.test_output.restype=C.c_size_t
    lib.test_sent.argtypes=[C.c_void_p,C.c_size_t];lib.test_sent.restype=C.c_size_t
    def mailbox(value):
        plain=dict_to_bytes(value)
        packet=bytes(SecretBox(derive_phase_key(master,'1111111111','0')).encrypt(plain,bytes(24)))
        message=dict_to_bytes({'type':'message','side':'1111111111','phase':'0','body':packet.hex()})
        # A complete real WebSocket frame, including an interleaved empty ping.
        wire=b'\x89\x00'+bytes([0x81,126])+len(message).to_bytes(2,'big')+message
        out=(U*32768)();n=C.c_size_t()
        assert lib.test_websocket(array(wire),len(wire),out,len(out),C.byref(n))==0
        assert bytes(out[:n.value])==message
        compact=(U*320)();cn=C.c_size_t()
        assert lib.test_mailbox(out,n.value,array(master),compact,len(compact),C.byref(cn))==2
        return json.loads(bytes(compact[:cn.value]))
    hint_message={'transit':{'abilities-v1':[{'type':'direct-tcp-v1'},{'type':'relay-v1'}], 'hints-v1':hints}}
    assert len(dict_to_bytes(hint_message))>768
    compact=mailbox(hint_message)
    relay=compact['transit']['hints-v1'][0]['hints'][0]
    assert relay['hostname']=='transit.magic-wormhole.io' and relay['port']==4001
    for name in ('GAME.UZE','a'*200+'.uze','caf\u00e9.uze'):
        compact=mailbox({'offer':{'file':{'filename':name,'filesize':70000}}})
        assert compact['offer']['file']['filesize']==70000
    print('PASS: default multi-interface desktop hints, long/unicode names, and full WebSocket messages fit SPI RAM')

    assert FileSender.CHUNK_SIZE==16384, 'test must use the unmodified desktop producer'
    data=bytes(range(256))*512+b'end'
    conn=Connection(None,None,None,'test');conn.send_box=SecretBox(HKDF(key,32,CTXinfo=b'transit_record_sender_key'));conn.send_nonce=0
    class Transport:
        chunks=[]
        def write(self,b):self.chunks.append(b)
    conn.transport=Transport()
    class Consumer:
        producer=None
        def registerProducer(self,p,streaming):self.producer=p
        def unregisterProducer(self):self.producer=None
        def write(self,b):conn.send_record(b)
    consumer=Consumer();FileSender().beginFileTransfer(io.BytesIO(data),consumer)
    while consumer.producer:consumer.producer.resumeProducing()
    wire=b''.join(conn.transport.chunks)
    written=[]
    @WRITE
    def write(ctx,p,n):written.append(C.string_at(p,n));return 1
    assert lib.test_receive_file(array(key),array(wire),len(wire),len(data),write)==0
    assert b''.join(written)==data and max(map(len,written))<=512
    ack=(U*512)();n=lib.test_sent(ack,len(ack));encoded=bytes(ack[:n])
    receiver_key=HKDF(key,32,CTXinfo=b'transit_record_receiver_key')
    result=json.loads(SecretBox(receiver_key).decrypt(encoded[4:]))
    assert result=={'ack':'ok','sha256':hashlib.sha256(data).hexdigest()}
    # One forged record must produce no file writes and no success ACK.
    corrupt=bytearray(wire);corrupt[100]^=1;written.clear()
    assert lib.test_receive_file(array(key),array(corrupt),len(corrupt),len(data),write)!=0
    assert not written and lib.test_sent(ack,len(ack))==0
    # Replayed record zero is rejected after the original authenticated chunk.
    first_size=4+int.from_bytes(wire[:4],'big');first=wire[:first_size];written.clear()
    replay=first+first
    assert lib.test_receive_file(array(key),array(replay),len(replay),32768,write)!=0
    assert b''.join(written)==data[:16384]
    # A larger standard SecretBox record crosses both the AVR 16-bit length
    # boundary and the SPI bank boundary. The whole 128 KiB staging area fits.
    large=bytes((i*17)&255 for i in range(131032))
    packet=bytes(SecretBox(HKDF(key,32,CTXinfo=b'transit_record_sender_key')).encrypt(large,bytes(24)))
    wire_big=len(packet).to_bytes(4,'big')+packet;written.clear()
    assert len(packet)==131072
    assert lib.test_receive_file(array(key),array(wire_big),len(wire_big),len(large),write)==0
    assert b''.join(written)==large
    written.clear();oversized=(131073).to_bytes(4,'big')
    assert lib.test_receive_file(array(key),array(oversized),len(oversized),1,write)!=0 and not written
    print('PASS: 128 KiB authenticated record staging crosses bank and 16-bit boundaries; oversized lengths rejected')
    ack_plain=dict_to_bytes({'ack':'ok','sha256':hashlib.sha256(data).hexdigest()})
    ack_packet=bytes(SecretBox(receiver_key).encrypt(ack_plain,bytes(24)))
    ack_wire=len(ack_packet).to_bytes(4,'big')+ack_packet
    position=0
    @READ
    def read(ctx,dst,wanted,actual):
        nonlocal position
        part=data[position:position+wanted];C.memmove(dst,part,len(part));actual[0]=len(part);position+=len(part);return 1
    assert lib.test_send_file(array(key),array(ack_wire),len(ack_wire),len(data),read)==0
    outgoing=(U*262144)();count=lib.test_output(outgoing,len(outgoing));outgoing=bytes(outgoing[:count])
    desktop=Connection(None,None,None,'receiver');desktop.receive_box=SecretBox(HKDF(key,32,CTXinfo=b'transit_record_sender_key'));desktop.next_receive_nonce=0
    decoded=[]
    while outgoing:
        size=int.from_bytes(outgoing[:4],'big');decoded.append(desktop._decrypt_record(outgoing[4:4+size]));outgoing=outgoing[4+size:]
    assert b''.join(decoded)==data
    print('PASS: C sender output decrypts with the unmodified desktop Connection and accepts its SHA-256 ACK')
    print(f'PASS: normal desktop FileSender/Connection -> {len(data)} file bytes -> matching SHA-256 ACK; tampering/replay rejected before affected SD writes')

with tempfile.TemporaryDirectory(prefix='worm-spi-') as td:
    so=Path(td)/'test.so'
    files=['uzenet_wormhole_transit.c','uzenet_wormhole_transport.c','uzenet_wormhole_filexfer.c','uw_websocket.c',
           'uw_rendezvous.c','uw_transit.c','uw_secretbox.c','uw_sha256.c','uw_hkdf.c','uw_filexfer.c','uw_filexfer_session.c',
           'uw_store_json.c','uw_mailbox_store.c','uw_mailbox_handshake.c','uw_wormhole_crypto.c','uw_spake2.c','uw_ed25519.c',
           'tests/store_memory.c','tests/store_bridge.c','tests/uzenet/test_wormhole_transit_transport.c']
    subprocess.run(['cc',*shlex.split(os.environ.get('UW_TEST_CFLAGS','')),'-shared','-fPIC','-O2','-Wall','-Wextra','-Werror','-std=c99','-DUW_EXTERNAL_STORE','-I'+str(ROOT),
                    *(str(ROOT/f) for f in files),'-o',str(so)],check=True)
    lib=C.CDLL(str(so))
    @defer.inlineCallbacks
    def run(reactor):
        sender=TransitSender('tcp:transit.magic-wormhole.io:4001',reactor=reactor)
        # Supply multiple normal interface addresses without opening a listener
        # in the test process; use the installed client's real hint builder.
        sender._get_direct_hints=lambda:defer.succeed([DirectTCPV1Hint('192.168.1.'+str(i),12345,0.0) for i in range(1,21)])
        hints=yield sender.get_connection_hints()
        assert not sender._no_listen
        check(lib,hints)
    task.react(run)
