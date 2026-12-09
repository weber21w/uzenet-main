"""Add the opt-in relay handlers to Room without replacing legacy paths."""
from pathlib import Path
root=Path(__file__).resolve().parents[2]
path=root/'uzenet-room/uzenet-room-server.c'
s=path.read_text()
if 'un_control_mode' in s:
    raise SystemExit('Room integration already installed; inspect changes instead of applying twice')
def replace(a,b):
    global s
    assert s.count(a)==1,repr(a)
    s=s.replace(a,b)
replace('int tls_read_error;', 'int tls_read_error;\n\tuint8_t un_control_mode; /* opt-in relay: suppress idle ready beacons */')
replace('static int wait_first_with_ready_beacon(', '#include "../custom-firmware/server/un_room.inc"\n\nstatic int wait_first_with_ready_beacon(')
replace('if(now >= next_beacon){','if(!c->un_control_mode && now >= next_beacon){')
replace('while(first == UN_CMD_LINK_PING || first == UN_CMD_INFO || first == UN_CMD_SET_LOCAL_COUNT){',
        'while(first == UN_CMD_LINK_PING || first == UN_CMD_INFO || first == UN_CMD_SET_LOCAL_COUNT || first == UR_OPEN || first == UR_CLOSE || first == UR_PEER_INFO){')
replace('\t\tif(first == UN_CMD_LINK_PING){\n\t\t\tuint8_t pong', '''\t\tif(first == UR_OPEN){
\t\t\tuint8_t request[UR_REQUEST], reply[UR_TICKET];
\t\t\trequest[0] = first;
\t\t\tif(!read_exact_deadline(c, request + 1, UR_REQUEST - 1, now_us() + 500000ULL)) goto fail;
\t\t\tset_client_identity(c, uid, permissions);
\t\t\tur_room_ticket(c, request, reply);
\t\t\tc->un_control_mode = 1;
\t\t\tif(!send_data_all(c, reply, sizeof(reply))) goto fail;
\t\t\tOPENSSL_cleanse(reply, sizeof(reply));
\t\t}else if(first == UR_PEER_INFO){
\t\t\tuint8_t target, reply[68];
\t\t\tif(!read_exact_deadline(c, &target, 1, now_us() + 500000ULL)) goto fail;
\t\t\tur_room_peer_info(c, target, reply);
\t\t\tif(!send_data_all(c, reply, sizeof(reply))) goto fail;
\t\t\tOPENSSL_cleanse(reply, sizeof(reply));
\t\t}else if(first == UR_CLOSE){
\t\t\tur_room_close(c);
\t\t\tc->un_control_mode = 0;
\t\t\tif(!send_data_all(c, "UNCX", 4)) goto fail;
\t\t}else if(first == UN_CMD_LINK_PING){
\t\t\tuint8_t pong''')
replace('\t\tif(n == 9){\n\t\t\thandle_udp_hello', '\t\tif(ur_room_datagram(pkt, n, &src)) continue;\n\n\t\tif(n == 9){\n\t\t\thandle_udp_hello')
path.write_text(s)
make=root/'uzenet-room/Makefile'
m=make.read_text()
# Additional prerequisites only: the include compiles as part of Room, including
# in existing regression tests which invoke the compiler directly.
m+='\n$(TARGET): ../custom-firmware/server/un_room.inc ../custom-firmware/src/un_relay.c ../custom-firmware/include/un_relay.h\n'
make.write_text(m)
print('Installed Room opt-in authenticated relay; legacy handlers retained.')
