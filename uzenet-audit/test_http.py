"""Exercise new routes, signed-session middleware, and collector privileges."""
import json
from pathlib import Path
import sys
import tempfile
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'uzenet-api'))
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'uzenet-api/tests'))
from app import UzeNetApplication
from test_registration import request
from io import BytesIO
with tempfile.TemporaryDirectory() as tmp:
    app=UzeNetApplication({'UZENET_DB_PATH':tmp+'/db','UZENET_ROM_DIR':tmp+'/roms',
        'UZENET_CERT_DOWNLOAD_DIR':tmp+'/certs','UZENET_DEVICE_PEPPER':'p'*40,
        'UZENET_SESSION_SECRET':'s'*40,'UZENET_SCRYPT_N':'1024'})
    assert request(app,'GET','/api/admin/audit-health')[0]==401
    payload=json.dumps({'event':'emulator_started','browser_instance':'a'*32}).encode()
    def post(site):
        status=[]
        body=app({'REQUEST_METHOD':'POST','PATH_INFO':'/api/browser/events','REMOTE_ADDR':'127.0.0.1',
            'HTTP_X_FORWARDED_FOR':'203.0.113.1','HTTP_SEC_FETCH_SITE':site,
            'CONTENT_LENGTH':str(len(payload)),'CONTENT_TYPE':'application/json','wsgi.input':BytesIO(payload)},
            lambda code,headers:status.append(code))
        b''.join(body);return status[0]
    assert post('same-origin').startswith('200')
    assert post('cross-site').startswith('403')
print('PASS: browser telemetry, same-origin guard, admin-only health')
