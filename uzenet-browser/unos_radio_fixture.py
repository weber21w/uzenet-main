"""Disposable deterministic Radio peer; real native C encoder, no external URLs."""
import argparse,ctypes as C,json,math,selectors,socket,struct,time
from pathlib import Path

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--room-socket',required=True);ap.add_argument('--codec',required=True);ap.add_argument('--stats',type=Path,required=True);args=ap.parse_args()
    codec=C.CDLL(args.codec);codec.uzenet_radio_adpcm_encode_packet.restype=C.c_size_t
    encoder=(C.c_uint8*2)(128,2);header=struct.Struct('>HBH')
    sock=socket.socket(socket.AF_UNIX,socket.SOCK_STREAM);sock.connect(args.room_socket);sock.setblocking(False)
    rx=bytearray();tx=bytearray();uid=42;playing=False;paused=False;capacity=3584;level=ack=sent=phase=0;due=time.monotonic();saved=0
    stats={'audio_packets':0,'audio_bytes':0,'commands':[],'paused':False,'playing':False}
    def emit(payload):tx.extend(header.pack(uid,1,len(payload))+payload)
    with selectors.DefaultSelector() as select:
      select.register(sock,selectors.EVENT_READ)
      while True:
        now=time.monotonic()
        if playing and not paused and now>=due and level+((sent-ack)&0xffffffff)+240<capacity*7//8:
            pcm=(C.c_uint8*240)(*[int(128+65*math.sin(2*math.pi*(phase+i)*330/15720)) for i in range(240)])
            out=(C.c_uint8*80)();n=codec.uzenet_radio_adpcm_encode_packet(encoder,2,pcm,240,out,80)
            # Preserve the fractional deadline. Resetting it to `now` on
            # every late poll slowly underfeeds the AVR despite perfect UART.
            emit(bytes(out[:n]));sent=(sent+240)&0xffffffff;phase+=240;due=max(due+240/15720,now-.1)
            stats['audio_packets']+=1;stats['audio_bytes']+=n
        select.modify(sock,selectors.EVENT_READ|(selectors.EVENT_WRITE if tx else 0))
        for _,events in select.select(.002):
            if events&selectors.EVENT_WRITE:
                try:n=sock.send(tx);del tx[:n]
                except BlockingIOError:pass
            if events&selectors.EVENT_READ:
                try:data=sock.recv(4096)
                except BlockingIOError:continue
                if not data:return
                rx.extend(data)
        while len(rx)>=5:
            who,tid,n=header.unpack_from(rx)
            if len(rx)<n+5:break
            command=bytes(rx[5:n+5]);del rx[:n+5]
            if tid!=1:continue
            uid=who
            if len(command)==16 and command[:1]==b'B':
                level=int.from_bytes(command[1:4],'little');capacity=int.from_bytes(command[4:7],'little');ack=int.from_bytes(command[12:16],'little');continue
            stats['commands'].append(command.decode('ascii',errors='replace'))
            if command==b'Hello 5 0FFF':sent=ack=level=0;emit(bytes((ord('V'),5,5,80,255,15,1,4)))
            elif command==b'Buttons':
                for i in range(6):emit(b'Q'+bytes((i,))+('Test preset '+str(i+1)).encode())
                emit(b'W\6')
            elif command==b'Settings':emit(b'P\0\x64\0\0\0')
            elif command.startswith(b'ButtonPlay '):
                playing=True;paused=False;due=now;emit(b'NUNOS native Radio');emit(b'M330 Hz native codec proof');emit(b'S\0PLAYING 2-BIT')
            elif command==b'Pause':paused=True;emit(b'S\0PAUSED')
            elif command==b'Resume':paused=False;due=now;emit(b'S\0PLAYING')
            elif command==b'Stop':playing=paused=False;emit(b'S\3STOPPED')
            elif command.startswith(b'SetVolume '):emit(b'S\0VOLUME SET')
        if now-saved>.1:
            stats.update(paused=paused,playing=playing)
            temp=args.stats.with_suffix('.new');temp.write_text(json.dumps(stats));temp.replace(args.stats);saved=now
        if len(tx)>8192:raise RuntimeError('Radio fixture output stalled')

if __name__=='__main__':main()
