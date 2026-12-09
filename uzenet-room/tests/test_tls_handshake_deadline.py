#!/usr/bin/env python3
"""Private socketpair regression for slow ESP TLS peers; no production access."""
from pathlib import Path
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='room-tls-deadline-') as temp:
    temp=Path(temp);crt=temp/'test.crt';key=temp/'test.key'
    subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-keyout',str(key),'-out',str(crt),'-days','1','-subj','/CN=localhost','-addext','subjectAltName=DNS:localhost'],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    for name,defines,arguments in [
        ('bounded',['-DTLS_FIRST_BYTE_TIMEOUT_US=200000ULL','-DTLS_HANDSHAKE_TIMEOUT_US=1000000ULL'],[]),
        ('legacy',['-DTLS_HANDSHAKE_TIMEOUT_US=5000000ULL'],['reject']),
        ('normal',[],['accept'])]:
        exe=temp/name
        subprocess.run(['cc','-O2','-Wall','-Wextra','-pthread',*defines,'-o',str(exe),str(ROOT/'tests/test_tls_handshake_deadline.c'),str(ROOT.parent/'uzenet-identity/uzenet-identity-client.c'),str(ROOT.parent/'uzenet-audit/native.c'),'-lssl','-lcrypto'],check=True)
        subprocess.run([str(exe),str(crt),str(key),*arguments],check=True,timeout=15)
