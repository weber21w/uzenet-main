#!/usr/bin/env python3
import argparse, socket, struct, time
UZRL_MAGIC=0x555A524C
UZRL_VERSION=1
HDR_FMT='!IBBBBIIIHH'
HDR_LEN=struct.calcsize(HDR_FMT)
CREATE_REQ=0x10
JOIN_REQ=0x11
HEARTBEAT=0x12
LEAVE=0x13
ROOM_CREATED=0x30
ROOM_JOINED=0x31
PEER_INFO=0x32
ERROR=0x3F
ROOM_REQ_FMT='!8sI16sBB2s'
PEER_INFO_FMT='!IIHBB16sBB2s16s'

def make_header(ptype, session_id=0, room_id=0, seq=0, flags=0, payload=b''):
	return struct.pack(HDR_FMT, UZRL_MAGIC, UZRL_VERSION, ptype, flags, HDR_LEN, session_id, room_id, seq, len(payload), 0) + payload

def make_room_req(room_code, app_id, name, want_direct=1, want_relay=1):
	rc=(room_code.encode('ascii','ignore')[:7]+b'\0').ljust(8,b'\0')
	nm=(name.encode('ascii','ignore')[:15]+b'\0').ljust(16,b'\0')
	return struct.pack(ROOM_REQ_FMT, rc, app_id, nm, want_direct, want_relay, b'\0\0')

def recv_packet(sock):
	data,addr=sock.recvfrom(2048)
	hdr=struct.unpack(HDR_FMT, data[:HDR_LEN])
	payload=data[HDR_LEN:HDR_LEN+hdr[8]]
	return hdr,payload,addr

def resolve_udp(server, port):
	infos=socket.getaddrinfo(server, port, socket.AF_UNSPEC, socket.SOCK_DGRAM)
	last_err=None
	for fam, stype, proto, _, sockaddr in infos:
		try:
			s=socket.socket(fam, stype, proto)
			s.settimeout(5.0)
			return s, sockaddr
		except OSError as e:
			last_err=e
	if last_err:
		raise last_err
	raise RuntimeError('no UDP address resolved')

ap=argparse.ArgumentParser()
ap.add_argument('--server', required=True)
ap.add_argument('--port', type=int, default=43810)
ap.add_argument('--create', action='store_true')
ap.add_argument('--join-room', default='')
ap.add_argument('--name', default='Player')
ap.add_argument('--app-id', type=lambda x:int(x,0), default=0x12345678)
args=ap.parse_args()
sock, dst=resolve_udp(args.server, args.port)
sid=0; rid=0
if args.create:
	sock.sendto(make_header(CREATE_REQ,payload=make_room_req('',args.app_id,args.name)), dst)
else:
	sock.sendto(make_header(JOIN_REQ,payload=make_room_req(args.join_room,args.app_id,args.name)), dst)
end=time.time()+10
while time.time()<end:
	hdr,payload,addr=recv_packet(sock)
	_,_,ptype,flags,_,sid0,rid0,seq,plen,_=hdr
	sid=sid0 or sid; rid=rid0 or rid
	print(f'rx type=0x{ptype:02X} flags=0x{flags:02X} sid=0x{sid0:08X} rid=0x{rid0:08X} from={addr} payload_len={len(payload)}')
	if ptype in (ROOM_CREATED, ROOM_JOINED):
		sock.sendto(make_header(HEARTBEAT,session_id=sid,room_id=rid,payload=struct.pack('!I',0xCAFEBABE)), dst)
	elif ptype == PEER_INFO and len(payload) >= struct.calcsize(PEER_INFO_FMT):
		peer_session_id, peer_ipv4_be, peer_port_be, peer_seat, pflags, peer_name, af, alen, _, raw_addr = struct.unpack(PEER_INFO_FMT, payload[:struct.calcsize(PEER_INFO_FMT)])
		peer_name = peer_name.split(b'\0',1)[0].decode('ascii','replace')
		if af == 6 and alen == 16:
			ip = socket.inet_ntop(socket.AF_INET6, raw_addr[:16])
		elif af == 4 and alen >= 4:
			ip = socket.inet_ntop(socket.AF_INET, raw_addr[:4])
		else:
			ip = socket.inet_ntop(socket.AF_INET, struct.pack('!I', peer_ipv4_be)) if peer_ipv4_be else 'unknown'
		print(f'peer session=0x{peer_session_id:08X} name={peer_name} seat={peer_seat} endpoint={ip}:{peer_port_be} af={af}')
		break
	elif ptype == ERROR:
		print(payload)
		break
sock.sendto(make_header(LEAVE,session_id=sid,room_id=rid), dst)
