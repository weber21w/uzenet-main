#!/usr/bin/env python3
from __future__ import annotations
import io,json,sys,tempfile
from pathlib import Path
from urllib.parse import urlparse

PROJECT=Path(__file__).resolve().parent.parent
REPO=PROJECT.parent
sys.path.insert(0,str(PROJECT)); sys.path.insert(0,str(REPO/'uzenet-score'))
from app import UzeNetApplication
from elo_core import record_match, RESULT_WIN, RESULT_DRAW


def request(app,method,target,body=None,cookie='',csrf=''):
    parsed=urlparse(target); encoded=json.dumps(body).encode() if body is not None else b''
    env={'REQUEST_METHOD':method,'PATH_INFO':parsed.path,'QUERY_STRING':parsed.query,'REMOTE_ADDR':'192.0.2.77',
         'CONTENT_TYPE':'application/json' if body is not None else '','CONTENT_LENGTH':str(len(encoded)),
         'HTTP_COOKIE':cookie,'HTTP_X_CSRF_TOKEN':csrf,'wsgi.input':io.BytesIO(encoded)}
    got={}
    def start(status,headers): got['status']=status
    payload=b''.join(app(env,start)); return int(got['status'].split()[0]),json.loads(payload or b'{}')

def session(app,uid):
    cookie=app._session_cookie(uid)[1].split(';',1)[0]
    status,me=request(app,'GET','/api/me',cookie=cookie); assert status==200
    return cookie,me['csrf_token']

with tempfile.TemporaryDirectory(prefix='uzenet-elo-api-') as td:
    root=Path(td)
    app=UzeNetApplication({'UZENET_DB_PATH':str(root/'accounts.db'),'UZENET_DEVICE_PEPPER':'elo-api-pepper-abcdefghijklmnopqrstuvwxyz',
        'UZENET_SESSION_SECRET':'elo-api-session-secret-abcdefghijklmnopqrstuvwxyz','UZENET_COOKIE_SECURE':'0','UZENET_SCRYPT_N':'1024',
        'UZENET_ROM_DIR': str(root / 'roms'),
        'UZENET_ROM_UPDATER_DIR': str(root / 'rom-updater'),
        'UZENET_CERT_DOWNLOAD_DIR':str(root/'certs')})
    admin,_=app.store.register('Elo_Admin','admin-password-123',None)
    a,_=app.store.register('Rated_A','rated-player-a-password',None)
    b,_=app.store.register('Rated_B','rated-player-b-password',None)
    with app.store.connect() as db:
        db.execute("INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(?,?,1)",(admin,'admin.access'))
        db.execute("INSERT INTO official_roms(room_rom_id,build,title,version,description,file_name,stored_name,file_size,sha256,created_at,updated_at) VALUES(?,?,?,?,?,?,?,?,?,?,?)",
                   ('GAME0001',1,'Rated Test Game','','','GAME.UZE','game.uze',1,'0'*64,1,1))
    admin_cookie,admin_csrf=session(app,admin)
    status,data=request(app,'POST','/api/admin/elo',{'room_rom_id':'GAME0001','enabled':True,'initial_rating':1300,'k_factor':24},admin_cookie,admin_csrf)
    assert status==200 and data['game']['initial_rating']==1300 and data['game']['k_factor']==24

    first=record_match(str(root/'accounts.db'),b'APIEL001','GAME0001',a,b,RESULT_WIN,now=10)
    assert (first['player1_before'],first['player1_after'])==(1300,1312)
    record_match(str(root/'accounts.db'),b'APIEL002','GAME0001',a,b,RESULT_DRAW,now=20)

    status,boards=request(app,'GET','/api/scores'); assert status==200
    assert boards['games'][0]['room_rom_id']=='GAME0001' and boards['games'][0]['name']=='Rated Test Game'
    assert boards['games'][0]['top'][0]['name']=='Rated_A'
    status,detail=request(app,'GET','/api/elo/GAME0001'); assert status==200
    assert detail['game']['matches']==2 and detail['game']['ratings'][0]['games']==2
    status,history=request(app,'GET','/api/admin/elo-history/GAME0001',cookie=admin_cookie); assert status==200
    assert len(history['matches'])==2 and history['matches'][0]['player1_name']=='Rated_A'
    assert history['matches'][0]['player1_before'] != history['matches'][0]['player1_after']

    player_cookie,_=session(app,a)
    status,mine=request(app,'GET','/api/account/elo',cookie=player_cookie); assert status==200
    assert mine['ratings'][0]['room_rom_id']=='GAME0001' and mine['ratings'][0]['games']==2

    # Reconfiguring the seed is prospective; existing players keep earned ratings.
    existing=mine['ratings'][0]['rating']
    status,_=request(app,'POST','/api/admin/elo',{'room_rom_id':'GAME0001','enabled':True,'initial_rating':1500,'k_factor':40},admin_cookie,admin_csrf)
    assert status==200
    status,mine2=request(app,'GET','/api/account/elo',cookie=player_cookie)
    assert mine2['ratings'][0]['rating']==existing

print('PASS: Elo admin config, public standings, account ratings, and prospective seed policy')
