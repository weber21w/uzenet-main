#!/usr/bin/env python3
from __future__ import annotations
import io,json,sys,tempfile
from pathlib import Path
from urllib.parse import urlparse

PROJECT=Path(__file__).resolve().parent.parent
REPO=PROJECT.parent
sys.path.insert(0,str(PROJECT)); sys.path.insert(0,str(REPO/'uzenet-score'))
from app import UzeNetApplication
from highscore_core import submit_score


def request(app,method,target,body=None,cookie='',csrf=''):
    parsed=urlparse(target); encoded=json.dumps(body).encode() if body is not None else b''
    env={'REQUEST_METHOD':method,'PATH_INFO':parsed.path,'QUERY_STRING':parsed.query,'REMOTE_ADDR':'192.0.2.88',
         'CONTENT_TYPE':'application/json' if body is not None else '','CONTENT_LENGTH':str(len(encoded)),
         'HTTP_COOKIE':cookie,'HTTP_X_CSRF_TOKEN':csrf,'wsgi.input':io.BytesIO(encoded)}
    got={}
    def start(status,headers): got['status']=status
    payload=b''.join(app(env,start)); return int(got['status'].split()[0]),json.loads(payload or b'{}')

def session(app,uid):
    cookie=app._session_cookie(uid)[1].split(';',1)[0]
    status,me=request(app,'GET','/api/me',cookie=cookie); assert status==200
    return cookie,me['csrf_token']

with tempfile.TemporaryDirectory(prefix='uzenet-highscore-api-') as td:
    root=Path(td)
    app=UzeNetApplication({'UZENET_DB_PATH':str(root/'accounts.db'),'UZENET_DEVICE_PEPPER':'highscore-api-pepper-abcdefghijklmnopqrstuvwxyz',
        'UZENET_SESSION_SECRET':'highscore-api-session-secret-abcdefghijklmnopqrstuvwxyz','UZENET_COOKIE_SECURE':'0','UZENET_SCRYPT_N':'1024',
        'UZENET_ROM_DIR': str(root / 'roms'),
        'UZENET_ROM_UPDATER_DIR': str(root / 'rom-updater'),
        'UZENET_CERT_DOWNLOAD_DIR':str(root/'certs')})
    admin,_=app.store.register('Score_Admin','admin-password-123',None)
    a,_=app.store.register('Score_A','score-player-a-password',None)
    b,_=app.store.register('Score_B','score-player-b-password',None)
    with app.store.connect() as db:
        db.execute("INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(?,?,1)",(admin,'admin.access'))
        db.execute("INSERT INTO official_roms(room_rom_id,build,title,version,description,file_name,stored_name,file_size,sha256,created_at,updated_at) VALUES(?,?,?,?,?,?,?,?,?,?,?)",
                   ('SOLITR01',1,'UzeSolitaire','','','SOL.UZE','sol.uze',1,'0'*64,1,1))
    admin_cookie,admin_csrf=session(app,admin)

    status,data=request(app,'POST','/api/admin/highscores',{
        'room_rom_id':'SOLITR01','board_id':2,'enabled':True,'sort_order':'low','name':'Expert Time','unit':'ms'
    },admin_cookie,admin_csrf)
    assert status==200 and data['board']['sort_order']=='low' and data['board']['name']=='Expert Time'

    one=submit_score(str(root/'accounts.db'),'SOLITR01',2,a,65000,now=10); assert not one['duplicate']
    dup=submit_score(str(root/'accounts.db'),'SOLITR01',2,a,65000,now=11); assert dup['duplicate']
    submit_score(str(root/'accounts.db'),'SOLITR01',2,b,65000,now=12) # same score, different user is valid
    submit_score(str(root/'accounts.db'),'SOLITR01',2,a,60000,now=13)

    status,scores=request(app,'GET','/api/scores'); assert status==200
    board=scores['highscore_boards'][0]
    assert board['room_rom_id']=='SOLITR01' and board['board_id']==2 and board['players']==2 and board['submissions']==3
    assert board['top'][0]['score']==60000 and board['top'][1]['score']==65000 and board['top'][2]['score']==65000
    assert board['top'][1]['rank']==2 and board['top'][2]['rank']==2

    status,detail=request(app,'GET','/api/highscores/SOLITR01/2'); assert status==200
    assert detail['board']['scores'][0]['name']=='Score_A' and detail['board']['scores'][0]['score']==60000

    a_cookie,_=session(app,a)
    status,mine=request(app,'GET','/api/account/highscores',cookie=a_cookie); assert status==200
    assert mine['boards'][0]['best_score']==60000 and mine['boards'][0]['submissions']==2

    status,hist=request(app,'GET','/api/admin/highscore-history/SOLITR01/2',cookie=admin_cookie); assert status==200
    assert len(hist['entries'])==3
    assert sum(1 for e in hist['entries'] if e['score']==65000)==2

print('PASS: high-score admin config, low-is-better public board, account best, and exact per-user dedupe')
