#!/usr/bin/env python3
from __future__ import annotations
import hashlib, os, struct, subprocess, tempfile, time
from pathlib import Path
import sys
HERE=Path(__file__).resolve().parent; sys.path.insert(0,str(HERE))
from fake_esp_at import FakeEspAt
from fixture_build import room_environment
import test_uzespy_official_update_e2e as e2e

class SerialClient:
    def __init__(self, esp): self.esp=esp; self.net=bytearray()
    def poll(self, deadline=0.05):
        end=time.monotonic()+deadline
        while time.monotonic()<end:
            x=self.esp.read(37)
            if x: self.net += x; continue
            time.sleep(.001)
    def send(self,p): self.esp.write_raw(p); self.poll(.01)
    def need(self,n,timeout=5):
        end=time.monotonic()+timeout
        while len(self.net)<n and time.monotonic()<end:self.poll(.02)
        if len(self.net)<n:raise TimeoutError((n,len(self.net)))
        out=bytes(self.net[:n]);del self.net[:n];return out
    def ready(self): self.send(b'\x37'); assert self.need(1)==b'\x38'
    def login(self):
        self.ready(); self.send(e2e.probe()); assert self.need(10)==bytes((0x36,0))+bytes(8)
    def tunnel_send(self,tid,p):self.send(bytes((0xf0|tid,len(p)))+p)
    def tunnel_recv(self,tid,timeout=5):
        end=time.monotonic()+timeout
        while time.monotonic()<end:
            if len(self.net)>=2:
                tag,n=self.net[0],self.net[1]
                if len(self.net)>=2+n:
                    p=bytes(self.net[2:2+n]);del self.net[:2+n]
                    if (tag&15)==tid:return p
                    continue
            self.poll(.02)
        raise TimeoutError('tunnel')

def main():
    with tempfile.TemporaryDirectory(prefix='fake-esp-uzespy-v2-') as td:
        t=Path(td);db=t/'accounts.db';romdir=t/'rom-files';romdir.mkdir();room_sock=t/'room.sock'
        uze=romdir/'radio.uze';e2e.make_uze(uze);e2e.create_db(db,uze.name,uze.stat().st_size,hashlib.sha256(uze.read_bytes()).hexdigest())
        sc,sk=t/'server.crt',t/'server.key';cc,ck=t/'client.crt',t/'client.key';e2e.make_cert(sc,sk,'localhost');e2e.make_client_cert(cc,ck)
        rp=e2e.shared_port();ip=e2e.tcp_port();bins=e2e.compile_all(t,rp,ip,room_sock,sc,sk)
        env=os.environ.copy();env['UZENET_DB_PATH']=str(db);env['UZENET_DEVICE_PEPPER']=e2e.PEPPER
        ident=subprocess.Popen([str(bins[0])],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.STDOUT,text=True);room=roms=radio=None
        try:
            e2e.wait_tcp(ip,ident);room_env=room_environment(env,t,romdir);room=subprocess.Popen([str(bins[1])],env=room_env,stdout=subprocess.DEVNULL,stderr=subprocess.STDOUT,text=True);e2e.wait_tcp(rp,room);e2e.wait_path(room_sock,room)
            renv=os.environ.copy();renv.update(UZENET_ROOM_SOCKET=str(room_sock),UZENET_DB_PATH=str(db),UZENET_ROM_DIR=str(romdir),UZENET_ROMS_STATUS_PATH=str(t/'roms-status.json'),UZENET_ROMS_CHUNK_DELAY_NS='10000000')
            roms=subprocess.Popen([str(bins[2])],env=renv,stdout=subprocess.DEVNULL,stderr=subprocess.STDOUT,text=True);radio=subprocess.Popen([str(bins[3])],stdout=subprocess.DEVNULL,stderr=subprocess.STDOUT,text=True);time.sleep(.15)
            # Initial direct proof binds the synthetic client cert in this test DB.
            with e2e.tls_connect(rp,cc,ck) as s:e2e.login(s,True)
            esp=FakeEspAt(lambda:e2e.tls_connect(rp,cc,ck),fragment=3);cli=SerialClient(esp)
            # No CONNECT/+IPD dependency: V2 starts directly on the raw saved TLS stream.
            cli.login();assert esp.default_baud==9600 and esp.current_baud==9600
            cli.tunnel_send(5,b'\x02');entry=None
            while True:
                p=cli.tunnel_recv(5)
                if p[:1]==b'E':entry=p
                if p[:1]==b'L':break
            assert entry and entry[4:12]==e2e.ROM_ID
            cli.tunnel_send(5,b'\x01'+e2e.ROM_ID+struct.pack('<I',e2e.BUILD-1))
            while True:
                p=cli.tunnel_recv(5)
                if p[:2]==b'S\x01':raise AssertionError(p)
                if p[:1]==b'C':
                    assert len(p)==6 and p[1]==2 and struct.unpack_from('<I',p,2)[0]==e2e.BUILD;break
            # Runtime title may change only UART_CUR. Escape retains the socket;
            # CIPSEND returns to passthrough and the raw Room link remains usable.
            esp.escape_passthrough();esp.command(b'AT+UART_DEF=115200');cli.poll(.01)
            assert esp.default_baud==9600 and esp.current_baud==9600
            esp.command(b'AT+UART_CUR=115200');cli.poll(.02);assert esp.current_baud==115200
            esp.command(b'AT+CIPSEND');cli.poll(.02);cli.net.clear();cli.ready()
            cli.tunnel_send(1,b'Hello 5 03FF')
            while cli.tunnel_recv(1)[:1]!=b'V':pass
            cli.tunnel_send(1,b'Ping')
            while True:
                p=cli.tunnel_recv(1)
                if p[:2]==b'S\x00' and b'PONG' in p:break
            # Firmware-owned SAVETRANSLINK reconnect restores default baud and raw TLS.
            esp.reconnect();cli.net.clear();assert esp.current_baud==9600
            cli.login();cli.tunnel_send(1,b'Hello 5 03FF')
            while cli.tunnel_recv(1)[:1]!=b'V':pass
            cli.tunnel_send(1,b'Ping')
            while True:
                p=cli.tunnel_recv(1)
                if p[:2]==b'S\x00' and b'PONG' in p:break
            esp.close()
        finally:
            for proc in (radio,roms,room,ident):e2e.stop(proc)
    print('PASS: fake ESP-AT 2.3 saved mutual-TLS passthrough, raw Room probe, updater, UART_CUR, firmware reconnect')
if __name__=='__main__':main()
