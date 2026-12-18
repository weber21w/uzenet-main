"""Exercise the AVR importer using generated, disposable RSA credentials."""
from pathlib import Path
import base64
import os
import struct
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='untool-ssl-import-') as directory:
    work=Path(directory);binary=work/'import-test'
    subprocess.run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
        '-fno-omit-frame-pointer','-I'+str(ROOT/'tests/fake'),'-I'+str(ROOT),
        str(ROOT/'tests/ssl_import_test.c'),str(ROOT/'ssl_import.c'),str(ROOT/'uzenet_cert.c'),'-o',str(binary)],check=True)
    os.chmod(work,0o700)
    key=work/'key.pem';cert=work/'cert.pem';pkcs8=work/'pkcs8.pem'
    subprocess.run(['openssl','genrsa','-traditional','-out',str(key),'2048'],check=True,capture_output=True)
    subprocess.run(['openssl','req','-new','-x509','-key',str(key),'-out',str(cert),'-days','1',
        '-subj','/CN=Disposable UNTool test'],check=True,capture_output=True)
    subprocess.run(['openssl','pkcs8','-topk8','-nocrypt','-in',str(key),'-out',str(pkcs8)],check=True,capture_output=True)
    c=cert.read_bytes();k=key.read_bytes();p=pkcs8.read_bytes();cases=0
    def check(name,data,result=0,private=key,fail=0):
        global cases
        path=work/'SSL.CRT';path.write_bytes(data)
        subprocess.run([str(binary),str(path),str(result),str(cert),str(private),str(fail)],check=True)
        cases+=1
    def image(kind,data):
        body=struct.pack('<BBH',kind,0,len(data))+data+b'\xff'*((-len(data))&3)
        return struct.pack('<HHI',0xf1f1,1,len(body))+body
    a=image(2,c);b=image(3,k);bundle=b'UZP2'+struct.pack('<HH',len(a),len(b))+a+b
    check('PEM',c+k)
    check('key first',k+c)
    check('CRLF',(c+k).replace(b'\n',b'\r\n'))
    check('CR only',(c+k).replace(b'\n',b'\r'))
    check('UTF-8 BOM',b'\xef\xbb\xbf'+c+k)
    check('spaces/tabs',b' \t\r\n'+b' '.join(bytes([x]) for x in c+k)+b' \n')
    check('PKCS8',c+p,private=pkcs8)
    check('UZP2',bundle)
    check('Base64',base64.b64encode(bundle))
    wrapped=base64.encodebytes(bundle).replace(b'\n',b' \t\r\n')
    check('Base64 wrapped',wrapped)
    check('Base64 spaces/tabs',b' \t'.join(base64.b64encode(bundle)[n:n+16] for n in range(0,len(base64.b64encode(bundle)),16)))
    check('empty',b'',1)
    check('oversize',b'x'*8193,2)
    check('short SD read',c+k,3,fail=2)
    check('truncated PEM',c+k[:-15],4)
    check('certificate only',c,6)
    check('key only',k,5)
    check('duplicate cert',c+c+k,4)
    check('duplicate key',c+k+k,4)
    check('trailing garbage',c+k+b'junk',4)
    check('bad base64',base64.b64encode(bundle)+b'!',4)
    check('bad PEM body',c.replace(b'\nM',b'\n!',1)+k,4)
    check('mismatched footer',c.replace(b'END CERTIFICATE',b'END PRIVATE KEY')+k,4)
    check('encrypted key',c+k.replace(b'RSA PRIVATE KEY',b'ENCRYPTED PRIVATE KEY'),4)
    check('truncated binary',bundle[:-1],4)
    check('corrupt lengths',bundle[:4]+b'\x01\x00'+bundle[6:],4)
    check('whitespace only',b' \t\r\n',4)
    # Test bad padding bits and missing padding with a bundle whose length needs it.
    padding_bundle=bundle
    extra_key=k
    while len(padding_bundle)%3==0:
        extra_key+=b'\n';extra=image(3,extra_key)
        padding_bundle=b'UZP2'+struct.pack('<HH',len(a),len(extra))+a+extra
    padded=base64.b64encode(padding_bundle)
    if padded.endswith(b'='):
        check('missing padding',padded.rstrip(b'='),4)
        check('extra padding',padded+b'=',4)
        at=len(padded.rstrip(b'='))-1
        alphabet=b'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/'
        index=alphabet.index(padded[at]);bad=padded[:at]+bytes([alphabet[index|1]])+padded[at+1:]
        check('nonzero padding bits',bad,4)
    der=b'\x30\x82\x0b\xb8'+b'\0'*3000
    large=b'-----BEGIN CERTIFICATE-----\n'+base64.encodebytes(der)+b'-----END CERTIFICATE-----\n'
    check('normalized data exceeds stage',large+k,2)
    print(f'PASS: {cases} SSL.CRT format, whitespace, bounds and I/O cases; exact PKI bytes; staging cleared')
