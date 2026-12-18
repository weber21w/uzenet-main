#!/usr/bin/env python3
from pathlib import Path
import socket, struct, subprocess, tempfile, time

ROOT=Path(__file__).resolve().parents[1]
TUNNEL=1

def exact(s,n):
    b=bytearray()
    while len(b)<n:
        c=s.recv(n-len(b))
        if not c: raise AssertionError("EOF")
        b.extend(c)
    return bytes(b)

def send(s,uid,p): s.sendall(struct.pack("!HBH",uid,TUNNEL,len(p))+p)
def recv(s):
    uid,t,n=struct.unpack("!HBH",exact(s,5)); assert t==TUNNEL
    return uid,exact(s,n)

def negotiate(s,uid):
    send(s,uid,b"Hello 5 03FF")
    u,p=recv(s)
    assert (u,p)==(uid,bytes((ord("V"),5,5,144,0xff,0x03,1,4))),p

def status(s,uid,code,text):
    u,p=recv(s); assert (u,p)==(uid,bytes((ord('S'),code))+text.encode()),p

def drain_stream_start(s,uid,initial=b"first.invalid"):
    status(s,uid,2,"CONNECTING")
    assert recv(s)==(uid,b"N"+initial)
    assert recv(s)==(uid,b"M")
    u,p=recv(s)
    assert u==uid
    if p==b"NTEST STATION":
        u,p=recv(s); assert u==uid
    assert p==b"MTEST STREAM",p
    status(s,uid,0,"PLAYING 1-BIT")
    u,a=recv(s); assert u==uid and a[0]==ord('A')

def main():
  with tempfile.TemporaryDirectory(prefix="uzenet-radio-resilience-") as td:
    td=Path(td); listener=socket.socket(); listener.bind(("127.0.0.1",0)); listener.listen(1)
    port=listener.getsockname()[1]; binary=td/"radio"
    manifest=td/"stations.tsv"; health=td/"station-health.tsv"
    manifest.write_text("C64\tHealth Station\thttps://one.invalid/live|https://two.invalid/live\n", encoding="utf-8")
    health.write_text(f"# generated_unix={int(time.time())}\n1\t1\t2\t42\tMP3\tHealth Station\n", encoding="utf-8")
    subprocess.run(["gcc","-std=c11","-O2","-Wall","-Wextra","-Werror","-pthread",
      "-DUZENET_RADIO_TEST_MODE=1",f"-DROOM_SVC_TCP_PORT={port}",
      f'-DFAVORITES_ROOT="{td / "favorites"}"',f'-DBUTTONS_ROOT="{td / "buttons"}"',f'-DSTATE_ROOT="{td / "state"}"',f'-DPREFERENCES_ROOT="{td / "preferences"}"',f'-DLEGACY_SETTINGS_ROOT="{td / "legacy-settings"}"',f'-DTRACKS_ROOT="{td / "tracks"}"',
      f'-DCURATED_MANIFEST_PATH="{manifest}"',f'-DCURATED_HEALTH_PATH="{health}"',"-o",str(binary),
      str(ROOT/"uzenet-radio-server.c"), str(ROOT.parent / "uzenet-audit/native.c"),str(ROOT/"uzenet-radio-protocol.c"), str(ROOT / "uzenet-radio-wallclock.c"), "-licui18n", "-licuuc", "-licudata",
      str(ROOT/"uzenet-radio-search.c"),str(ROOT/"uzenet-radio-defaults.c"),
      str(ROOT/"uzenet-radio-favorites.c"),str(ROOT/"uzenet-radio-buttons.c"),
      str(ROOT/"uzenet-radio-playlist.c"),str(ROOT/"uzenet-radio-state.c"),
      str(ROOT/"uzenet-radio-manifest.c"),str(ROOT/"uzenet-radio-settings.c"),str(ROOT.parent/"uzenet-common"/"uzenet-preferences.c"),
      str(ROOT/"uzenet-radio-tracks.c"),str(ROOT/"uzenet-radio-metadata.c"),str(ROOT/"uzenet-radio-dsp.c"),str(ROOT/"uzenet-radio-health.c"),str(ROOT/"uzenet-radio-url-policy.c")],check=True)
    proc=subprocess.Popen([str(binary)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    conn,_=listener.accept(); conn.settimeout(5); uid=77
    try:
      negotiate(conn,uid)
      send(conn,uid,b"Buttons")
      buttons=[]
      while True:
        u,p=recv(conn); assert u==uid
        if p[0]==ord('Q'): buttons.append(p)
        elif p[0]==ord('W'): assert p==b"W\x06"; break
        else: raise AssertionError(p)
      assert [p[2:].decode() for p in buttons] == ["ZZAP","CRASH","ERICADE","SLAY","NECTAR","SEGA"]
      send(conn,uid,b"ButtonSetFavorite 6 0")
      status(conn,uid,0,"RADIO BUTTON SAVED")
      assigned=[]
      while True:
        u,p=recv(conn); assert u==uid
        if p[0]==ord('Q'): assigned.append(p)
        elif p[0]==ord('W'): break
        else: raise AssertionError(p)
      assert assigned[5][2:]==b"ZZAP"
      send(conn,uid,b"ButtonReset")
      status(conn,uid,0,"RADIO BUTTONS RESET")
      reset=[]
      while True:
        u,p=recv(conn); assert u==uid
        if p[0]==ord('Q'): reset.append(p)
        elif p[0]==ord('W'): break
        else: raise AssertionError(p)
      assert reset[5][2:]==b"SEGA"
      send(conn,uid,b"Favorites")
      fav=[]
      while True:
        u,p=recv(conn); assert u==uid
        if p[0]==ord('F'): fav.append(p)
        elif p[0]==ord('E'): break
        else: raise AssertionError(p)
      assert len(fav)==7 and fav[0].startswith(b"F\x00ZZAP") and fav[1].startswith(b"F\x01CRASH")
      status(conn,uid,0,"FAVORITES READY")
      send(conn,uid,b"FavoriteRestore All")
      status(conn,uid,0,"DEFAULT FAVORITES REPLACED")
      restored=[]
      while True:
        u,p=recv(conn); assert u==uid
        if p[0]==ord('F'): restored.append(p)
        elif p[0]==ord('E'): break
        else: raise AssertionError(p)
      assert len(restored)==7
      status(conn,uid,0,"FAVORITES READY")
      send(conn,uid,b"FavoriteMove 1 U")
      status(conn,uid,0,"FAVORITE MOVED")
      moved=[]
      while True:
        u,p=recv(conn); assert u==uid
        if p[0]==ord('F'): moved.append(p)
        elif p[0]==ord('E'): break
        else: raise AssertionError(p)
      assert moved[0].startswith(b"F\x00CRASH") and moved[1].startswith(b"F\x01ZZAP")
      status(conn,uid,0,"FAVORITES READY")
      send(conn,uid,b"Stream https://first.invalid/live|https://second.invalid/live")
      drain_stream_start(conn,uid)
      send(conn,uid,b"Diag")
      u,d=recv(conn); assert u==uid and len(d)==9 and d[0]==ord('D') and d[4]==2,d
      send(conn,uid,b"Recent")
      assert recv(conn)==(uid,b"H\x00first.invalid")
      assert recv(conn)==(uid,b"J\x01")
      status(conn,uid,0,"RECENT READY")
      send(conn,uid,b"Curated C64")
      results=[]
      while True:
        u,p=recv(conn); assert u==uid
        if p[0]==ord('R'): results.append(p)
        elif p[0]==ord('L'): break
        else: raise AssertionError(p)
      assert results == [b"R\x00Health Station"],results
      status(conn,uid,0,"CURATED READY")
      send(conn,uid,b"PlayIndex 0")
      drain_stream_start(conn,uid,b"Health Station")
      send(conn,uid,b"Diag")
      u,d=recv(conn); assert u==uid and d[4]==2,d
      send(conn,uid,b"ResumeLast")
      drain_stream_start(conn,uid,b"Health Station")
      send(conn,uid,b"Restart")
      drain_stream_start(conn,uid,b"TEST STATION")
    finally:
      proc.terminate(); conn.close(); listener.close()
      out,_=proc.communicate(timeout=3)
      if proc.returncode not in (-15,-9,0): raise AssertionError(out)
    # A same-station Restart keeps the earned depth; other starts reset it.
    assert "stream restart (kept)" in out, out
  print("PASS: fallback source state, recent/resume, curated list, restart keeps depth, diagnostics")
if __name__=="__main__": main()
