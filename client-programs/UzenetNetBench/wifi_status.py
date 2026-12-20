"""Optional Linux Wi-Fi transmit acknowledgements; store headers, never payloads.

SO_WIFI_STATUS requests a real mac80211 TX report. TCP also needs nonzero
SO_TIMESTAMPING flags to propagate the request in this kernel. This changes
mac80211's transmit path, so report it as an instrumented comparison.
"""
import json,socket,struct,time

def tcp_header(data):
    offset=0
    if len(data)>=14 and data[12:14]in (b'\x08\x00',b'\x81\x00',b'\x88\xa8'):
        kind=int.from_bytes(data[12:14],'big');offset=14
        for unused in range(2):
            if kind not in (0x8100,0x88a8):break
            if len(data)<offset+4:return None
            kind=int.from_bytes(data[offset+2:offset+4],'big');offset+=4
        if kind!=0x0800:return None
    if len(data)<offset+20 or data[offset]>>4!=4 or data[offset+9]!=6:return None
    ihl=(data[offset]&15)*4;total=int.from_bytes(data[offset+2:offset+4],'big')
    if ihl<20 or len(data)<offset+ihl+20 or int.from_bytes(data[offset+6:offset+8],'big')&0x1fff:return None
    start=offset+ihl;sport,dport,seq,ack=struct.unpack_from('!HHII',data,start);thl=(data[start+12]>>4)*4
    if thl<20 or total<ihl+thl or 18081 not in (sport,dport):return None
    return dict(source=socket.inet_ntoa(data[offset+12:offset+16]),destination=socket.inet_ntoa(data[offset+16:offset+20]),source_port=sport,destination_port=dport,sequence=seq,acknowledgement=ack,TCP_bytes=total-ihl-thl,IP_bytes=total)

class WifiTxStatus:
    def __init__(self,sock,path):
        self.sock=sock;self.path=path;self.counts=dict(acked=0,failed=0,other_error_records=0,malformed_status=0,unparsed_headers=0,read_errors=0)
        sock.setsockopt(socket.SOL_SOCKET,41,1)  # SO_WIFI_STATUS
        sock.setsockopt(socket.SOL_SOCKET,37,18) # SO_TIMESTAMPING: TX_SOFTWARE|SOFTWARE
        self.log=path.open('x');self.write(dict(event='enabled',SO_WIFI_STATUS=1,SO_TIMESTAMPING=18,scope='PC-to-AP Wi-Fi acknowledgement only; instrumented TX path; no payload logging'))
    def write(self,row):
        self.log.write(json.dumps(dict(time=time.time(),**row))+'\n');self.log.flush()
    def drain(self):
        for unused in range(512):
            try:data,control,flags,address=self.sock.recvmsg(128,512,socket.MSG_ERRQUEUE|socket.MSG_DONTWAIT)
            except BlockingIOError:return
            except OSError as exc:
                self.counts['read_errors']+=1;self.write(dict(event='read-error',errno=exc.errno));return
            statuses=[v for level,kind,v in control if level==socket.SOL_SOCKET and kind==41]
            if not statuses:self.counts['other_error_records']+=1;continue
            if len(statuses)!=1 or len(statuses[0])!=4 or struct.unpack('i',statuses[0])[0]not in (0,1):
                self.counts['malformed_status']+=1;continue
            acked=bool(struct.unpack('i',statuses[0])[0]);self.counts['acked'if acked else'failed']+=1
            header=tcp_header(data)
            if header is None:self.counts['unparsed_headers']+=1
            self.write(dict(event='wifi-tx-status',acked=acked,header=header,received_header_bytes=len(data),data_truncated=bool(flags&socket.MSG_TRUNC),ancillary_truncated=bool(flags&socket.MSG_CTRUNC)))
    def close(self):
        self.write(dict(event='summary',**self.counts));self.log.close()
