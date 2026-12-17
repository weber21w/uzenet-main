#!/usr/bin/env python3
"""Test the production C protocol through real local Room + Identity mutual TLS.

All identities and certificates are generated in a temporary private fixture.
Never contacts the production service or modifies the source checkout.
"""
import argparse
import ctypes as C
import json
from pathlib import Path
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
import time
from verify_uzenet import Client,WRAPPER,ROOT
sys.path.insert(0,str(ROOT/'server'))
from oregon_service import OregonService,serve


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--server-root',type=Path,required=True)
    p.add_argument('--fixture-tools',type=Path,required=True)
    a=p.parse_args();sys.path.insert(0,str(a.fixture_tools))
    from uzenet_local import LocalNetwork
    with tempfile.TemporaryDirectory(prefix='oregon-room-') as d:
        d=Path(d);fixture=LocalNetwork(a.server_root,d/'network',players=2,baud=9600)
        sockets=[];bus=None;worker=None;errors=[]
        try:
            fixture.start()
            bus=socket.socket(socket.AF_UNIX);bus.connect(str(Path(fixture.runtime.name)/'room.sock'))
            service=OregonService()
            def run():
                try:serve(bus,service)
                except (OSError,EOFError):pass
                except Exception as error:errors.append(repr(error))
            worker=threading.Thread(target=run,daemon=True);worker.start()
            wrapper=d/'wrapper.c';wrapper.write_text(WRAPPER);clients=[]
            for i,record in enumerate(fixture.identities):
                lib=d/f'client{i}.so'
                subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC','-I',str(ROOT),
                    str(wrapper),str(ROOT/'online/oregon_online.c'),'-o',str(lib)],check=True)
                client=Client(lib,('Alice','Bob')[i]);client.party.month=3+6*i
                clients.append(client)
                context=ssl.create_default_context(cafile=str(d/'network/localhost.crt'))
                context.load_cert_chain(str(record['certificate']),str(record['key']))
                sock=context.wrap_socket(socket.create_connection(('127.0.0.1',fixture.room_port)),server_hostname='localhost')
                sock.setblocking(False);sockets.append(sock)
            def frames(n):
                for _ in range(n):
                    for client,sock in zip(clients,sockets):
                        try:
                            data=sock.recv(255)
                            if data:client.inject(data)
                        except (ssl.SSLWantReadError,BlockingIOError):pass
                        client.tick();wire=client.sent()
                        if wire:sock.sendall(wire)
                    time.sleep(.002)
            frames(1000)
            assert not errors,errors
            assert [c.view.status for c in clients]==[4,4],[(c.view.status,c.view.peer) for c in clients]
            assert [c.view.peer for c in clients]==[1002,1001]
            assert [c.view.name for c in clients]==[b'Bob',b'Alice']
            # An AVR chapter reboot must reuse ESP's existing authenticated TLS
            # socket. Room will not send a second identify RSVP on that socket.
            clients[0].lib.OregonOnlineInit(1);frames(800)
            assert clients[0].view.status==4 and clients[0].view.peer==1002
            frames(30);assert clients[0].lib.OregonOnlineSay(1)
            frames(120);assert clients[1].view.received and clients[1].view.phrase==1
            report={'status':'PASS','transport':'actual Room + Identity, two generated authenticated TLS identities',
                    'uids':[1001,1002],'client':'production portable C','encounter':'same route; different in-game months',
                    'chat':'Alice phrase 1 delivered to Bob','chapter_reinitialize_same_tls':'PASS','inventory_changes':0,'production_connections':0}
            (ROOT/'tests/results/uzenet_room.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
        finally:
            for sock in sockets:sock.close()
            if bus:
                bus.shutdown(socket.SHUT_RDWR);bus.close()
            if worker:worker.join(timeout=2)
            fixture.stop()
if __name__=='__main__':main()
