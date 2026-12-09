"""Native and Python browser gateway parity for variable-width ready games."""
import ctypes as C
import hashlib,hmac,subprocess,tempfile
from pathlib import Path
from packet_gateway import PacketGateway
class State(C.Structure):
 _fields_=[('request',C.c_ubyte*25),('ticket',C.c_ubyte*68),('requested',C.c_int),('keyed',C.c_int)]
root=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as tmp:
 libpath=Path(tmp)/'gateway.so'
 subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',str(root/'native_gateway.c'),'-lcrypto','-o',str(libpath)],check=True)
 lib=C.CDLL(str(libpath))
 for profile,total in ((6,4),(9,2),(9,4),(10,4),(11,4)):
  for width in ((2,) if profile==11 else (1,) if total==2 else range(1,5)):
   g=PacketGateway();state=State()
   request=bytes([0x79,profile])+b'WIDEGAME'+bytes(8)+bytes([1,total,(48 if profile==10 else 32 if profile==11 else 16 if profile==9 else 0)|width])+b'test'
   g.control(request);assert lib.gateway_control(C.byref(state),request,len(request))
   ticket=bytearray(68);ticket[:4]=b'UNCT';ticket[4]=profile;ticket[6:10]=b'test';ticket[10:18]=b'match123';ticket[22:26]=bytes([0,1,(1<<total)-1,width]);ticket[32:64]=bytes(range(32))
   g.accept_ticket(bytes(ticket));assert lib.gateway_ticket(C.byref(state),bytes(ticket),68)
   for kind,count in ((3,0),(14 if profile==9 else 13,0),(11,3),(12,0),(0x84,0),(0x8c,0),(0x8a,3),(0x8b,0)):
    if profile==6 and kind in (13,0x8c):continue
    wide=kind in (3,0x84) and width>2
    n=40+(16 if wide else 8)*(1+count);p=bytearray(n)
    p[:4]=b'UNR2';p[4]=kind;p[6:14]=b'match123';p[14]=1;p[23]=width|(count<<6)
    p[24:n-16]=bytes((i*71+33)&255 for i in range(n-40))
    outgoing=kind<128
    if not outgoing:p[-16:]=hmac.digest(bytes(range(32)),bytes([7 if kind in (0x8a,0x8b) else 1])+p[:-16],hashlib.sha256)[:16]
    expected=g.seal(bytes(p)) if outgoing else g.receive(bytes(p))
    actual=C.create_string_buffer(bytes(p));assert lib.gateway_packet(C.byref(state),actual,n,int(outgoing))
    assert actual.raw[:n]==expected
    if not outgoing:
     p[24]^=1;bad=C.create_string_buffer(bytes(p));assert g.receive(bytes(p)) is None and not lib.gateway_packet(C.byref(state),bad,n,0)
   # Oversized/redundant wide input and truncation are rejected by both gateways.
   if width>2:
    for n,encoded_width in ((48,width),(56,width|64),(72,width|64)):
     p=bytearray(n);p[:4]=b'UNR2';p[4]=3;p[6:14]=b'match123';p[23]=encoded_width
     assert not g.valid(p,True)
     assert not lib.gateway_packet(C.byref(state),C.create_string_buffer(bytes(p)),n,1)
 for local,total,width in ((2,4,17),(1,3,17),(1,2,18),(1,4,16),(1,4,21),(1,4,49)):
  request=bytes([0x79,9])+b'BADCONF1'+bytes(8)+bytes([local,total,width])+b'test'
  assert not lib.gateway_control(C.byref(State()),request,len(request))
  try:PacketGateway().control(request)
  except ValueError:pass
  else:raise AssertionError((local,total,width))
 print('PASS: Python/native widths 1..4, legacy/four-seat drop-in, input/admission/OOB MAC parity, tamper and malformed configuration/size rejection')
