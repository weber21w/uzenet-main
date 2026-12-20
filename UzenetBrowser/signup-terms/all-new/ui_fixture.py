from pathlib import Path
import json,os
from wsgiref.simple_server import make_server,WSGIRequestHandler
ROOT=Path(__file__).resolve().parent
os.environ.setdefault('UZENET_API_SOURCE',str(ROOT/'test-deps'))
from test_accounts import NewAccounts,Factory
case=NewAccounts();case.setUp();code=case.invitation();factory=Factory()
try:
 def dispatch(environ,start):
  path=environ['PATH_INFO']
  if path.startswith('/api/'):return case.app(environ,start)
  if path=='/fixture/redeem':
   case.app.store.redeem_invite(code,factory,None);start('200 OK',[('Content-Type','application/json')]);return [b'{"ok":true}']
  if path=='/fixture/result':
   with case.app.store.connect() as db:receipts=[dict(r) for r in db.execute('SELECT version,terms_sha256,source FROM account_agreements')]
   data={'users':case.count('users'),'pending':case.count('pending_account_agreements'),'agreements':receipts}
   start('200 OK',[('Content-Type','application/json')]);return [json.dumps(data).encode()]
  if path.startswith('/app.css'):file=ROOT.parents[2]/'uzenet-site/app.css';kind='text/css'
  elif path in ('/console-agreement.html','/console-agreement.js'):file=ROOT/'staged/site'/Path(path).name;kind='text/javascript' if path.endswith('.js') else 'text/html'
  else:start('404 Not Found',[]);return [b'Not found']
  data=file.read_bytes();start('200 OK',[('Content-Type',kind)]);return [data]
 class Quiet(WSGIRequestHandler):
  def log_message(self,*_):pass
 with make_server('127.0.0.1',0,dispatch,handler_class=Quiet) as server:
  print(json.dumps({'url':f'http://127.0.0.1:{server.server_port}','invitation':code}),flush=True);server.serve_forever()
finally:case.tearDown()
