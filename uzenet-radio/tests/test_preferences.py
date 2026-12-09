#!/usr/bin/env python3
"""Persistent settings, favorite rename, startup, and track-history command path."""
from pathlib import Path
import socket, struct, subprocess, tempfile

ROOT=Path(__file__).resolve().parents[1]
TUNNEL=1

def exact(s,n):
    b=bytearray()
    while len(b)<n:
        c=s.recv(n-len(b))
        if not c: raise AssertionError('EOF')
        b.extend(c)
    return bytes(b)

def send(s,uid,p): s.sendall(struct.pack('!HBH',uid,TUNNEL,len(p))+p)
def recv(s):
    uid,t,n=struct.unpack('!HBH',exact(s,5)); assert t==TUNNEL
    return uid,exact(s,n)
def expect(s,uid,payload):
    got=recv(s); assert got==(uid,payload),got

def settings(s,uid,policy,volume,tone,normalize,resume,rate=1):
    expect(s,uid,bytes((ord('P'),policy,volume,tone,normalize,resume,rate)))
def negotiate(s,uid):
    send(s,uid,b"Hello 5 03FF")
    u,p=recv(s)
    assert (u,p)==(uid,bytes((ord("V"),5,5,144,0xff,0x03,1,4))),p

def status(s,uid,code,text):
    expect(s,uid,bytes((ord('S'),code))+text.encode())

def drain_favorites(s,uid):
    names=[]
    while True:
        u,p=recv(s); assert u==uid
        if p[0]==ord('F'): names.append(p[2:].decode())
        elif p[0]==ord('E'):
            assert p[1]==len(names)
            u,ready=recv(s); assert u==uid and ready[:2]==bytes((ord('S'),0)),ready
            return names
        else: raise AssertionError(p)

def main():
  with tempfile.TemporaryDirectory(prefix='uzenet-radio-preferences-') as name:
    td=Path(name); listener=socket.socket(); listener.bind(('127.0.0.1',0)); listener.listen(1)
    port=listener.getsockname()[1]; binary=td/'radio'
    sources=['uzenet-radio-server.c','uzenet-radio-protocol.c','uzenet-radio-wallclock.c','uzenet-radio-search.c',
      'uzenet-radio-defaults.c','uzenet-radio-favorites.c','uzenet-radio-buttons.c','uzenet-radio-playlist.c','uzenet-radio-state.c',
      'uzenet-radio-manifest.c','uzenet-radio-settings.c','uzenet-radio-tracks.c',
      'uzenet-radio-metadata.c','uzenet-radio-dsp.c','uzenet-radio-health.c','uzenet-radio-url-policy.c','../uzenet-common/uzenet-preferences.c','../uzenet-audit/native.c']
    subprocess.run(['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pthread',
      '-DUZENET_RADIO_TEST_MODE=1',f'-DROOM_SVC_TCP_PORT={port}',
      f'-DFAVORITES_ROOT="{td/"favorites"}"',f'-DBUTTONS_ROOT="{td/"buttons"}"',f'-DSTATE_ROOT="{td/"state"}"',
      f'-DPREFERENCES_ROOT="{td/"preferences"}"',f'-DLEGACY_SETTINGS_ROOT="{td/"legacy-settings"}"',f'-DTRACKS_ROOT="{td/"tracks"}"',
      f'-DCURATED_MANIFEST_PATH="{td/"missing.tsv"}"','-o',str(binary),
      *[str(ROOT/x) for x in sources], "-licui18n", "-licuuc", "-licudata"],check=True)
    proc=subprocess.Popen([str(binary)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    conn,_=listener.accept(); conn.settimeout(5); uid=123
    try:
      negotiate(conn,uid)
      send(conn,uid,b'Startup')
      settings(conn,uid,0,100,0,1,1)
      favorites=drain_favorites(conn,uid)
      assert favorites and favorites[0]=='ZZAP Radio - C64 SID'

      for command,expected,reply in [
        (b'SetPolicy Reliable',(1,100,0,1,1),'POLICY RELIABLE 1-BIT START'),
        (b'SetVolume 80',(1,80,0,1,1),'VOLUME 80%'),
        (b'SetTone Warm',(1,80,1,1,1),'TONE WARM'),
        (b'SetNormalize Off',(1,80,1,0,1),'NORMALIZE OFF'),
        (b'SetAutoResume Off',(1,80,1,0,0),'AUTO RESUME OFF')]:
          send(conn,uid,command); settings(conn,uid,*expected); status(conn,uid,0,reply)
      send(conn,uid,b'Settings'); settings(conn,uid,1,80,1,0,0)

      for arg,rate,label in [(b'31469',2,'31.47 KHZ'),(b'Auto',0,'AUTO'),(b'15720',1,'15.7 KHZ')]:
          send(conn,uid,b'SetSampleRate '+arg)
          settings(conn,uid,1,80,1,0,0,rate)
          status(conn,uid,0,'SAMPLE RATE '+label)
      send(conn,uid,b'SetSampleRate 48000')
      status(conn,uid,1,'SAMPLE RATE AUTO/15720/31469')
      send(conn,uid,b'FavoriteRename 0 CRASH TEST')
      status(conn,uid,0,'FAVORITE RENAMED')
      renamed=drain_favorites(conn,uid); assert renamed[0]=='CRASH TEST'

      send(conn,uid,b'Stream http://example.invalid/live')
      status(conn,uid,2,'CONNECTING')
      expect(conn,uid,b'Nexample.invalid'); expect(conn,uid,b'M')
      # Test worker supplies official station and cleaned track metadata.
      u,p=recv(conn); assert u==uid
      if p==b'NTEST STATION': u,p=recv(conn); assert u==uid
      assert p==b'MTEST STREAM',p
      status(conn,uid,0,'PLAYING 1-BIT')
      u,p=recv(conn); assert u==uid and p[0]==ord('A')
      send(conn,uid,b'Stop')
      while True:
          u,p=recv(conn); assert u==uid
          if p==bytes((ord('S'),3))+b'STOPPED': break
      send(conn,uid,b'Tracks')
      u,p=recv(conn); assert u==uid and p[:2]==bytes((ord('T'),0)) and p[2:]==b'TEST STREAM'
      expect(conn,uid,bytes((ord('K'),1))); status(conn,uid,0,'TRACK HISTORY READY')
      send(conn,uid,b'TrackClear'); status(conn,uid,0,'TRACK HISTORY CLEARED')
      expect(conn,uid,bytes((ord('K'),0))); status(conn,uid,0,'NO TRACK HISTORY')
    finally:
      proc.terminate(); conn.close(); listener.close()
      try: out,_=proc.communicate(timeout=3)
      except subprocess.TimeoutExpired: proc.kill(); out,_=proc.communicate(timeout=3)
      if proc.returncode not in (-9,0): raise AssertionError(out)
  print('PASS: synchronized settings, favorite rename, startup, and track history')

if __name__=='__main__': main()
