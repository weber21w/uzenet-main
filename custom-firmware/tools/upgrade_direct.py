"""Add PEER_INFO to the already-installed opt-in Room control loop."""
from pathlib import Path
root=Path(__file__).resolve().parents[2]
path=root/'uzenet-room/uzenet-room-server.c'
s=path.read_text()
if 'ur_room_peer_info(c,' in s:raise SystemExit('Direct integration already installed.')
old='first == UR_OPEN || first == UR_CLOSE)'
assert s.count(old)==1
s=s.replace(old,'first == UR_OPEN || first == UR_CLOSE || first == UR_PEER_INFO)')
old='\t\t}else if(first == UR_CLOSE){'
assert s.count(old)==1
s=s.replace(old,'''\t\t}else if(first == UR_PEER_INFO){
\t\t\tuint8_t target, reply[68];
\t\t\tif(!read_exact_deadline(c, &target, 1, now_us() + 500000ULL)) goto fail;
\t\t\tur_room_peer_info(c, target, reply);
\t\t\tif(!send_data_all(c, reply, sizeof(reply))) goto fail;
\t\t\tOPENSSL_cleanse(reply, sizeof(reply));
\t\t}else if(first == UR_CLOSE){''')
path.write_text(s)
print('Installed TLS peer offers; legacy and relay v1 paths retained.')
