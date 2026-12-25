"""Python/native browser authentication parity for native arena state."""
import ctypes as C
import hashlib,hmac,subprocess,tempfile
from pathlib import Path
from packet_gateway import PacketGateway
class State(C.Structure):
    _fields_=[('request',C.c_ubyte*25),('ticket',C.c_ubyte*68),('requested',C.c_int),('keyed',C.c_int)]
root=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as tmp:
    library=Path(tmp)/'gateway.so'
    subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',str(root/'native_gateway.c'),'-lcrypto','-o',str(library)],check=True)
    native=C.CDLL(str(library));cases=0
    for slot in range(4):
        for compat in (75,76):
            g=PacketGateway();state=State()
            request=b'\x79\x08JNBBOT01'+bytes([compat,0,0,0])+b'JB\x02\0'+bytes([1,4,33])+b'test'
            g.control(request);assert native.gateway_control(C.byref(state),request,len(request))
            ticket=bytearray(68);ticket[:4]=b'UNCT';ticket[4]=8;ticket[6:10]=b'test'
            ticket[10:18]=b'match123';ticket[22:26]=bytes([slot,1<<slot,15,1]);ticket[32:64]=bytes(range(32))
            g.accept_ticket(bytes(ticket));assert native.gateway_ticket(C.byref(state),bytes(ticket),68)
            packet=bytearray(48)
            packet[0]=0xC0|(slot<<4)|0x01;packet[1]=0
            packet[2:6]=b'matc';packet[6:10]=b'\x01\0\0\0'
            packet[10]=0x27;packet[11]=20;packet[12]=1;packet[16:18]=b'\x03\0';packet[18]=slot
            packet[-16:]=hmac.digest(bytes(range(32)),b'\x01'+packet[:-16],hashlib.sha256)[:16]
            output=C.create_string_buffer(bytes(packet))
            assert bool(native.gateway_packet(C.byref(state),output,len(packet),0))==(compat==76)
            assert bool(g.receive(bytes(packet)))==(compat==76)
            if compat==76:assert output.raw[:48]==g.receive(bytes(packet))
            for index in (0,2,10,11,16,47):
                altered=bytearray(packet);altered[index]^=1
                output=C.create_string_buffer(bytes(altered))
                assert not native.gateway_packet(C.byref(state),output,len(altered),0)
                assert g.receive(bytes(altered)) is None;cases+=1
            packet[-16:]=bytes(16);output=C.create_string_buffer(bytes(packet))
            assert not native.gateway_packet(C.byref(state),output,len(packet),1)
            try:g.seal(bytes(packet))
            except ValueError:pass
            else:raise AssertionError('Browser forged server state')
            cases+=2
    print('PASS',cases,'arena gateway cases: four seats, compatibility isolation, authenticated server-only state and tamper rejection')
