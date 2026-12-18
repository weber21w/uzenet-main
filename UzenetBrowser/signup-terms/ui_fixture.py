"""Local-only real signup API + staged site for the agreement UI check."""
from pathlib import Path
import json,tempfile
from wsgiref.simple_server import make_server,WSGIRequestHandler
from test_agreement import UzeNetApplication,config,ROOT

with tempfile.TemporaryDirectory(prefix='signup-agreement-ui-') as temporary:
    app=UzeNetApplication(config(Path(temporary)))
    def dispatch(environ,start):
        path=environ['PATH_INFO']
        if path.startswith('/api/'):return app(environ,start)
        if path=='/fixture/result':
            with app.store.connect() as db:
                users=db.execute('SELECT COUNT(*) FROM users').fetchone()[0]
                rows=[dict(row) for row in db.execute('SELECT version,terms_sha256,source FROM account_agreements')]
            start('200 OK',[('Content-Type','application/json')]);return [json.dumps({'users':users,'agreements':rows}).encode()]
        if path=='/account.html':body=b'<h1>Fixture account created</h1>';kind='text/html'
        elif path in ('/register.html','/register.js') or path.startswith('/service-agreement'):
            file=ROOT/'staged/site'/Path(path).name
            if not file.is_file():start('404 Not Found',[]);return [b'Not found']
            body=file.read_bytes();kind='text/javascript' if path.endswith('.js') else 'text/html'
        elif path.startswith('/app.css'):
            body=(ROOT.parents[1]/'uzenet-site/app.css').read_bytes();kind='text/css'
        else:body=b'';kind='text/javascript'
        start('200 OK',[('Content-Type',kind),('Content-Length',str(len(body)))]);return [body]
    class Quiet(WSGIRequestHandler):
        def log_message(self,*_):pass
    with make_server('127.0.0.1',0,dispatch,handler_class=Quiet) as server:
        print(json.dumps({'url':f'http://127.0.0.1:{server.server_port}'}),flush=True)
        server.serve_forever()
