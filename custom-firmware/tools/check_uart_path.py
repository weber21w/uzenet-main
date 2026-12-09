"""Exercise the actual ESP diagnostic matcher against the PC wire protocol."""
from pathlib import Path
import ctypes as c,subprocess,tempfile,sys,random,json
R=Path(__file__).resolve().parents[1];P=R.parent/'client-programs/UzenetNetBench';sys.path.insert(0,str(P));import protocol as nb
class Stream(c.Structure):
 _fields_=[(k,c.c_uint32)for k in ('bytes','frames','first_bad','bad_word','bad_at','rng','crc','sequence')]+[('at',c.c_uint16)]+[(k,c.c_uint8)for k in ('armed','finished','prefix_n','match')]+[('prefix',c.c_uint8*4)]
with tempfile.TemporaryDirectory()as t:
 lib=Path(t)/'trace.so';subprocess.run(['gcc','-shared','-fPIC','-O2','-Wall','-Wextra','-Werror','-I'+str(R/'include'),str(R/'src/un_uart_path.c'),'-o',str(lib)],check=True)
 l=c.CDLL(str(lib));l.unut_init.argtypes=[c.POINTER(Stream)];l.unut_feed.argtypes=[c.POINTER(Stream),c.c_char_p,c.c_size_t,c.c_uint32]
 seed=0x1336597c;wire=b''.join(nb.frame(1,i,seed,nb.UP)for i in range(100));cases=0
 def feed(data,chunks):
  s=Stream();l.unut_init(c.byref(s));offset=0
  for count in chunks:
   part=data[offset:offset+count];l.unut_feed(c.byref(s),part,len(part),1234);offset+=len(part)
  if offset<len(data):l.unut_feed(c.byref(s),data[offset:],len(data)-offset,1234)
  return s
 for stride in (1,2,3,7,104,128,512,528,1024,1460,65536):
  data=b'AT\r\nnoise\0'+wire+b'UZR1ignored-tail';s=feed(data,[stride]*((len(data)+stride-1)//stride));assert(s.frames,s.first_bad,s.finished)==(100,0xffffffff,1);cases+=1
 for index in (12,104,527,528,529,2345,40000):
  data=bytearray(wire);data[index]^=1;s=feed(bytes(data),[113,2,1010,3]);assert s.first_bad==index,(index,s.first_bad);assert s.bad_at==1234;cases+=1
 for deleted in (160,1460,29200):
  offset=2868;data=wire[:offset]+wire[offset+deleted:];s=feed(data,[1,500,1400]);want=next(i for i,(a,b)in enumerate(zip(wire,data))if a!=b);assert s.first_bad==want;cases+=1
 s=feed(b'UZU1random ciphertext, not a valid bench header',[1]*48);assert not s.armed;cases+=1
 # Actual ACK parser: IPv4/TCP metadata, truncation, fragments, options and port guards.
 import struct
 l.unut_ack_tcp.argtypes=[c.c_char_p,c.c_size_t,c.c_size_t,c.POINTER(c.c_uint32)]
 l.unut_ack_ethernet.argtypes=[c.c_char_p,c.c_size_t,c.POINTER(c.c_uint32)]
 tcp=struct.pack('!HHIIBBHHH',18081,50171,0,0x1234fedc,0x50,0x10,64000,0,0)
 ip=bytes.fromhex('4500002800004000400600000a53f4ba0a53f404')
 ethernet=bytes(12)+b'\x08\x00'+ip+tcp
 def checked(data,want):
  ack=c.c_uint32(0xaabbccdd);got=l.unut_ack_ethernet(data,len(data),c.byref(ack));assert got==want
  assert ack.value==(0x1234fedc if want else 0xaabbccdd)
 checked(ethernet,1);cases+=1
 for count in range(len(ethernet)):
  checked(ethernet[:count],0);cases+=1
 for offset,value in ((12,0x86),(14,0x65),(14,0x44),(16,1),(20,0x20),(21,1),(23,17),(34,0),(46,0x40),(47,0)):
  broken=bytearray(ethernet);broken[offset]=value;checked(bytes(broken),0);cases+=1
 # A chained TCP pbuf may hold only its fixed header in the first fragment.
 opt=bytearray(tcp);opt[12]=0x60;ack=c.c_uint32()
 assert l.unut_ack_tcp(bytes(opt),20,24,c.byref(ack))==1 and ack.value==0x1234fedc;cases+=1
 assert l.unut_ack_tcp(bytes(opt),19,24,c.byref(ack))==0;cases+=1
 assert l.unut_ack_tcp(bytes(opt),20,23,c.byref(ack))==0;cases+=1
 print(json.dumps(dict(passed=True,cases=cases,state_bytes=c.sizeof(Stream),payload_storage_bytes=0)))
