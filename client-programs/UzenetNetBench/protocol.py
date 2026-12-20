"""The PC half of protocol.h. No Radio or Room dependencies."""
import struct,zlib

PAYLOAD=512
FRAME=528
COMMAND=32
RESULT=60
HELLO=20
GAPS=28
DOWN,UP,DUPLEX=1,2,3
class ProtocolError(Exception):pass
def crc(data):return zlib.crc32(data)&0xffffffff
def checked(data,magic,length):
    if len(data)!=length or data[:4]!=magic or crc(data[:-4])!=int.from_bytes(data[-4:],'little'):
        raise ProtocolError('Invalid '+magic.decode()+' length, magic or CRC')
    return data
def command(phase,mode,down,up,rate,timeout_ms,seed):
    data=struct.pack('<4sBBHIIIII',b'UZC1',phase,mode,0,down,up,rate,timeout_ms,seed)
    return data+struct.pack('<I',crc(data))
def pattern(seed,seq,direction):
    x=(seed^((seq*0x9e3779b9)&0xffffffff)^(0xd04e1234 if direction==DOWN else 0xa1105678))or 1
    data=bytearray()
    for _ in range(PAYLOAD):
        x^=(x<<13)&0xffffffff;x^=x>>17;x^=(x<<5)&0xffffffff
        data.append(0x80|(x&0x7f))
    return bytes(data)
def frame(phase,seq,seed,direction):
    data=struct.pack('<4sBBIH',b'UZD1'if direction==DOWN else b'UZU1',phase,0,seq,PAYLOAD)+pattern(seed,seq,direction)
    return data+struct.pack('<I',crc(data))
def verify_frame(data,phase,seq,seed,direction):
    checked(data,b'UZD1'if direction==DOWN else b'UZU1',FRAME)
    if data[4]!=phase or data[5]or int.from_bytes(data[6:10],'little')!=seq or int.from_bytes(data[10:12],'little')!=PAYLOAD:
        raise ProtocolError('Frame phase, sequence or payload length mismatch')
    if data[12:-4]!=pattern(seed,seq,direction):raise ProtocolError('Frame pattern mismatch')
def hello(data):
    checked(data,b'UZH1',20)
    baud,clock,payload,flags=struct.unpack_from('<IIHH',data,4)
    if payload!=PAYLOAD or flags&~15 or(flags&5)==5:raise ProtocolError('Unsupported payload or flags')
    return dict(baud=baud,clock_hz=clock,payload_bytes=payload,tls=bool(flags&1),radio_features=bool(flags&2),udp=bool(flags&4),gap_report=bool(flags&8))
def ready(data,phase,mode):
    checked(data,b'UZA1',12)
    if data[4:8]!=bytes((phase,mode,0,0)):raise ProtocolError('Ready phase/mode mismatch')
def result(data):
    checked(data,b'UZR1',RESULT)
    names=('down_bytes','up_bytes','down_blocks','up_blocks','crc_errors','pattern_errors','sequence_errors','malformed',
           'elapsed_ticks','max_rx_gap_ticks','max_poll_gap_ticks','rx_fault_count')
    return dict(phase=data[4],mode=data[5],status=data[6],uart_fault_bits=data[7],**dict(zip(names,struct.unpack_from('<12I',data,8))))
def gaps(data,phase):
    checked(data,b'UZG1',GAPS)
    if data[4]!=phase:raise ProtocolError('Gap report phase mismatch')
    a,b,c,d,at,total=struct.unpack_from('<4H2I',data,8)
    return dict(over_50ms=a,over_150ms=b,over_300ms=c,over_1s=d,longest_gap_at_byte=at,received_bytes=total)
