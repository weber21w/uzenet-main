"""Read-only integration check against an actual staged catalog (WSL/Linux)."""
import os,socket,sqlite3,struct,subprocess,tempfile,time,sys
from pathlib import Path
from test_roms import svc_send,svc_recv,ROOT

def main(path):
    with tempfile.TemporaryDirectory() as tmp:
        endpoint=Path(tmp)/'room.sock';listener=socket.socket(socket.AF_UNIX,socket.SOCK_STREAM)
        listener.bind(str(endpoint));listener.listen();listener.settimeout(10)
        env={**os.environ,'UZENET_ROOM_SOCKET':str(endpoint),'UZENET_DB_PATH':str(path/'catalog.sqlite'),
            'UZENET_ROM_DIR':str(path),'UZENET_ROMS_STATUS_PATH':str(Path(tmp)/'status.json')}
        p=subprocess.Popen([str(ROOT/'uzenet-roms-server')],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.PIPE)
        try:
            conn,_=listener.accept();conn.settimeout(10);svc_send(conn,b'\x02');entries=[]
            while True:
                payload=svc_recv(conn)[2]
                if payload[:1]==b'L':assert struct.unpack_from('<H',payload,1)[0]==len(entries);break
                assert payload[:1]==b'E';assert struct.unpack_from('<H',payload,1)[0]==len(entries);entries.append(payload)
            assert len(entries)==191
            with sqlite3.connect(path/'catalog.sqlite') as db:
                rows=db.execute('SELECT id,build,file_name,file_size,crc32 FROM rom_files WHERE file_name IN (?,?)',('UTEMPEST.LVL','UZESID.UZE')).fetchall()
            assert len(rows)==2
            for identity,build,name,size,crc in rows:
                svc_send(conn,b'\x03'+identity.encode()+struct.pack('<IIII',build,size-64,64,40000))
                assert svc_recv(conn)[2][:2]==b'S\x00'
                data=svc_recv(conn)[2];assert data[:1]==b'D' and struct.unpack_from('<I',data,1)[0]==size-64
                with (path/name).open('rb') as f:f.seek(size-64);assert data[6:]==f.read(64)
                assert svc_recv(conn)[2]==b'Z'+struct.pack('<II',size,crc)
            conn.close()
            print('PASS: actual 191-entry archive catalog and high-offset reads from 136 MB UZE / 443 MB companion')
        finally:
            p.terminate();p.wait(timeout=5);listener.close()
if __name__=='__main__':main(Path(sys.argv[1]))
