#!/usr/bin/env python3
"""Software-only UzeSpy path: cert -> Room -> updater -> atomic SD replace -> Radio reconnect."""
from __future__ import annotations

import hashlib, hmac, os, socket, sqlite3, ssl, struct, subprocess, sys, tempfile, time, zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
API = ROOT / "uzenet-api"
IDENTITY = ROOT / "uzenet-identity"
ROOM = ROOT / "uzenet-room"
ROMS = ROOT / "uzenet-roms"
RADIO = ROOT / "uzenet-radio"
sys.path.insert(0, str(API))
from esp_cert import generate_esp_certificate, parse_esp_certificate  # noqa: E402

CODE=b"12345678"; PEPPER="uzespy-e2e-device-pepper-0123456789abcdef"; UID=1; ROM_ID=b"UZRADIO1"; BUILD=42
TUNNEL_RADIO=1; TUNNEL_UPDATER=5


def tcp_port():
    s=socket.socket(); s.bind(("127.0.0.1",0)); p=s.getsockname()[1]; s.close(); return p

def shared_port():
    for _ in range(100):
        p=tcp_port(); u=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
        try: u.bind(("127.0.0.1",p))
        except OSError: u.close(); continue
        u.close(); return p
    raise RuntimeError("no shared port")

def wait_tcp(port, proc, timeout=5):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        if proc.poll() is not None: raise RuntimeError(proc.stdout.read() if proc.stdout else "process died")
        try:
            with socket.create_connection(("127.0.0.1",port),timeout=.1): return
        except OSError: time.sleep(.02)
    raise TimeoutError(port)

def wait_path(path:Path, proc, timeout=5):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        if proc.poll() is not None: raise RuntimeError(proc.stdout.read() if proc.stdout else "process died")
        if path.exists(): return
        time.sleep(.02)
    raise TimeoutError(path)

def stop(proc):
    if proc is None:return ""
    if proc.poll() is None: proc.terminate()
    try:return proc.communicate(timeout=3)[0] or ""
    except subprocess.TimeoutExpired: proc.kill(); return proc.communicate(timeout=3)[0] or ""

def make_cert(cert,key,cn):
    subprocess.run(["openssl","req","-x509","-newkey","rsa:2048","-nodes","-keyout",str(key),"-out",str(cert),"-days","1","-subj",f"/CN={cn}"],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)

def make_client_cert(cert,key):
    e=dict(parse_esp_certificate(generate_esp_certificate())); cert.write_bytes(e["certificate"]); key.write_bytes(e["private_key"])

def code_hash(): return hmac.new(PEPPER.encode(),CODE,hashlib.sha256).hexdigest()

def make_uze(path:Path):
    hdr=bytearray(512); hdr[:6]=b"UZEBOX"; program=bytes((i*13+7)&255 for i in range(1537)); struct.pack_into("<I",hdr,8,len(program)); path.write_bytes(hdr+program)

def create_db(path, stored, file_size, sha):
    db=sqlite3.connect(path); db.executescript((API/"schema.sql").read_text()); now=int(time.time())
    db.execute("INSERT INTO users(id,display_name,password_hash,status,created_at,updated_at) VALUES(1,'UzeSpy E2E','x','active',?,?)",(now,now))
    for perm in ("room.use","radio.use","updater.use","roms.download"):
        db.execute("INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(1,?,?)",(perm,now))
    db.execute("INSERT INTO device_codes(id,user_id,label,code_hash,code_last4,created_at) VALUES(1,1,'E2E',?,?,?)",(code_hash(),CODE[-4:].decode(),now))
    db.execute("INSERT INTO official_roms(room_rom_id,build,title,version,description,file_name,stored_name,file_size,sha256,uploaded_by,created_at,updated_at) VALUES(?,?,?,?,?,?,?,?,?,?,?,?)",(ROM_ID.decode(),BUILD,"UzeNet Radio","e2e","","UZRADIO.UZE",stored,file_size,sha,1,now,now))
    db.commit(); db.close()

def compile_all(tmp, room_port, identity_port, room_sock, cert,key):
    identity=tmp/"identity"; room=tmp/"room"; roms=tmp/"roms"; radio=tmp/"radio"
    subprocess.run(["gcc","-std=c11","-O2","-Wall","-Wextra","-Werror",f"-DIDENTITY_TCP_PORT={identity_port}",f"-I{IDENTITY/'tests/include'}","-o",str(identity),str(IDENTITY/"uzenet-identity-server.c"),"-lcrypto","-Wl,-l:libsqlite3.so.0"],check=True)
    subprocess.run(["gcc","-std=c11","-O2","-Wall","-Wextra","-Werror","-pthread",f"-DPORT={room_port}",f"-DUDP_PORT={room_port}",f"-DIDENTITY_TCP_PORT={identity_port}",f'-DROOM_SVC_SOCK_PATH="{room_sock}"',f'-DCERT_FILE="{cert}"',f'-DKEY_FILE="{key}"',"-o",str(room),str(ROOM/"uzenet-room-server.c"),"-lssl","-lcrypto"],check=True)
    subprocess.run(["gcc","-std=c11","-O2","-Wall","-Wextra","-Werror","-pthread","-o",str(roms),str(ROMS/"uzenet-roms-server.c"),str(ROMS/"uzenet-roms-protocol.c"),"-lsqlite3"],check=True)
    subprocess.run(["gcc","-std=c11","-D_POSIX_C_SOURCE=200809L","-O2","-Wall","-Wextra","-Werror","-pthread","-DUZENET_RADIO_TEST_MODE=1",f'-DROOM_SOCKET_PATH="{room_sock}"',f'-DRADIO_STATUS_PATH="{tmp/"radio-status.json"}"',f'-DFAVORITES_ROOT="{tmp/"favorites"}"',f'-DBUTTONS_ROOT="{tmp/"buttons"}"',f'-DSTATE_ROOT="{tmp/"state"}"',f'-DPREFERENCES_ROOT="{tmp/"prefs"}"',f'-DLEGACY_SETTINGS_ROOT="{tmp/"legacy"}"',f'-DTRACKS_ROOT="{tmp/"tracks"}"',f'-DHEALTH_PATH="{tmp/"health.tsv"}"',"-o",str(radio),str(RADIO/"uzenet-radio-server.c"),str(RADIO/"uzenet-radio-protocol.c"),str(RADIO/"uzenet-radio-clock.c"),str(RADIO/"uzenet-radio-search.c"),str(RADIO/"uzenet-radio-defaults.c"),str(RADIO/"uzenet-radio-favorites.c"),str(RADIO/"uzenet-radio-buttons.c"),str(RADIO/"uzenet-radio-playlist.c"),str(RADIO/"uzenet-radio-state.c"),str(RADIO/"uzenet-radio-manifest.c"),str(RADIO/"uzenet-radio-settings.c"),str(RADIO/"uzenet-radio-tracks.c"),str(RADIO/"uzenet-radio-metadata.c"),str(RADIO/"uzenet-radio-dsp.c"),str(RADIO/"uzenet-radio-health.c"),str(RADIO/"uzenet-radio-url-policy.c"),str(ROOT/"uzenet-common/uzenet-preferences.c")],check=True)
    return identity,room,roms,radio

def tls_connect(port,cert,key):
    c=ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT); c.check_hostname=False;c.verify_mode=ssl.CERT_NONE;c.minimum_version=ssl.TLSVersion.TLSv1_2;c.maximum_version=ssl.TLSVersion.TLSv1_2;c.load_cert_chain(str(cert),str(key)); raw=socket.create_connection(("127.0.0.1",port),timeout=5); s=c.wrap_socket(raw,server_hostname="localhost");s.settimeout(5);return s

def probe(rom=b"UZESPY00"): return bytes((0x20,))+rom+bytes((0x26,0,0,0x35,0))
def recv_exact(s,n):
    out=bytearray()
    while len(out)<n:
        x=s.recv(n-len(out))
        if not x: raise EOFError
        out+=x
    return bytes(out)
def login(s,with_code=False): s.sendall((CODE if with_code else b"")+probe()); assert recv_exact(s,10)==bytes((0x36,0))+bytes(8)
def send_tunnel(s,tid,payload): assert len(payload)<=255;s.sendall(bytes((0xF0|tid,len(payload)))+payload)
def recv_tunnel(s,want=None):
    while True:
        h=recv_exact(s,2); tag,n=h; data=recv_exact(s,n); tid=tag&0x0f
        if want is None or tid==want:return tid,data

def catalog(s):
    send_tunnel(s,TUNNEL_UPDATER,b"\x02"); rows=[]
    while True:
        _,p=recv_tunnel(s,TUNNEL_UPDATER)
        if p[:1]==b"L": return rows
        if p[:1]==b"E": rows.append(p)
        elif p[:1]==b"S" and p[1]==1: raise RuntimeError(p[2:].decode(errors="replace"))
def get_rom(s, sdroot:Path, corrupt=False):
    final=sdroot/"UZRADIO.UZE"; stage=sdroot/"UZRADIO.NEW"; stage.unlink(missing_ok=True)
    send_tunnel(s,TUNNEL_UPDATER,b"\x03"+ROM_ID+struct.pack("<I",BUILD)); crc=0; expected_off=0; altered=False
    with stage.open("wb") as f:
        while True:
            _,p=recv_tunnel(s,TUNNEL_UPDATER)
            if p[:1]==b"S":
                if p[1]==1: raise RuntimeError(p[2:].decode(errors="replace"))
                continue
            if p[:1]==b"D":
                off=struct.unpack_from("<I",p,1)[0];n=p[5];data=bytearray(p[6:]);assert len(data)==n;
                if off!=expected_off: raise AssertionError(f"offset {off} expected {expected_off} n={n}")
                if corrupt and not altered and off>=512: data[0]^=0x01;altered=True
                f.write(data);crc=zlib.crc32(data,crc);expected_off+=n;continue
            if p[:1]==b"Z":
                size=struct.unpack_from("<I",p,1)[0];want=struct.unpack_from("<I",p,5)[0];break
            raise AssertionError(p[:8])
    if expected_off!=size or (crc&0xffffffff)!=want:
        stage.unlink(missing_ok=True); return False
    # Fixed-size official files preserve their existing allocation. This models
    # the AVR updater's journaled in-place commit: do not unlink/recreate a file
    # whose allocated size already matches the incoming image.
    if final.exists() and final.stat().st_size==size:
        with stage.open("rb") as src, final.open("r+b") as dst:
            while True:
                block=src.read(64*1024)
                if not block: break
                dst.write(block)
            dst.flush(); os.fsync(dst.fileno())
        stage.unlink()
    else:
        os.replace(stage,final)
    return True

def expect_radio_pong(s):
    send_tunnel(s,TUNNEL_RADIO,b"Hello 5 03FF")
    saw_caps=False
    end=time.monotonic()+3
    while time.monotonic()<end:
        _,p=recv_tunnel(s,TUNNEL_RADIO)
        if p[:1]==b"V": saw_caps=True;break
        if p[:1]==b"S" and p[1]==1: raise RuntimeError(p)
    assert saw_caps
    send_tunnel(s,TUNNEL_RADIO,b"Ping")
    end=time.monotonic()+3
    while time.monotonic()<end:
        _,p=recv_tunnel(s,TUNNEL_RADIO)
        if p[:2]==b"S\x00" and b"PONG" in p:return
    raise AssertionError("no Radio PONG")

def main():
    with tempfile.TemporaryDirectory(prefix="uzespy-e2e-") as td:
        t=Path(td);db=t/"accounts.db";romdir=t/"romsdir";romdir.mkdir();sdroot=t/"sd";sdroot.mkdir(); room_sock=t/"room.sock"
        uze=romdir/"radio-current.uze";make_uze(uze);sha=hashlib.sha256(uze.read_bytes()).hexdigest();create_db(db,uze.name,uze.stat().st_size,sha)
        old=b"UZEBOX-OLD-IMAGE"; (sdroot/"UZRADIO.UZE").write_bytes(old)
        sc,sk=t/"server.crt",t/"server.key";cc,ck=t/"client.crt",t/"client.key";make_cert(sc,sk,"localhost");make_client_cert(cc,ck)
        rp=shared_port();ip=tcp_port(); bins=compile_all(t,rp,ip,room_sock,sc,sk)
        env=os.environ.copy();env["UZENET_DB_PATH"]=str(db);env["UZENET_DEVICE_PEPPER"]=PEPPER
        ident=subprocess.Popen([str(bins[0])],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); room=roms=radio=None
        try:
            wait_tcp(ip,ident); room=subprocess.Popen([str(bins[1])],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True);wait_tcp(rp,room);wait_path(room_sock,room)
            renv=os.environ.copy();renv.update(UZENET_ROOM_SOCKET=str(room_sock),UZENET_DB_PATH=str(db),UZENET_ROM_DIR=str(romdir),UZENET_ROMS_STATUS_PATH=str(t/"roms-status.json"),UZENET_ROMS_CHUNK_DELAY_NS="10000000")
            roms=subprocess.Popen([str(bins[2])],env=renv,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); radio=subprocess.Popen([str(bins[3])],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True);time.sleep(.15)
            with tls_connect(rp,cc,ck) as s: login(s,True)
            with tls_connect(rp,cc,ck) as s:
                login(s,False); rows=catalog(s);assert len(rows)==1 and rows[0][3:11]==ROM_ID and struct.unpack_from("<I",rows[0],11)[0]==BUILD
                assert (sdroot/"UZRADIO.UZE").read_bytes()==old
                # Deliberately corrupt one staged transfer. CRC rejection must delete
                # the .NEW file and preserve the previously installed ROM.
                assert not get_rom(s,sdroot,True)
                assert (sdroot/"UZRADIO.UZE").read_bytes()==old
                assert not (sdroot/"UZRADIO.NEW").exists()
                # A subsequent valid transfer commits atomically.
                assert get_rom(s,sdroot,False)
                padded=uze.read_bytes()+b"\xff"*(61952-uze.stat().st_size)
                assert (sdroot/"UZRADIO.UZE").read_bytes()==padded
                inode_before=(sdroot/"UZRADIO.UZE").stat().st_ino
                assert get_rom(s,sdroot,False)
                assert (sdroot/"UZRADIO.UZE").stat().st_ino==inode_before
                assert (sdroot/"UZRADIO.UZE").read_bytes()==padded
                expect_radio_pong(s)
            # A fresh TLS socket models ESP-AT SAVETRANSLINK/CIPRECONNINTV reconnect; certificate-only identity and Radio v5 recover.
            with tls_connect(rp,cc,ck) as s: login(s,False);expect_radio_pong(s)
        finally:
            outs=[stop(x) for x in (radio,roms,room,ident)]
            for proc,out in zip((radio,roms,room,ident),outs):
                if proc is not None and proc.returncode not in (-15,-9,-13,0): raise RuntimeError(f"daemon rc={proc.returncode}\n{out}")
    print("PASS: certificate bind/relogin -> Room -> compact updater -> CRC/atomic replace -> Radio v5 reconnect")
if __name__=="__main__": main()
