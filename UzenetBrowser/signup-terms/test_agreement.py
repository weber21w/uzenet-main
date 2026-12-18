#!/usr/bin/env python3
"""Disposable WSGI/SQLite acceptance checks; no real mail, accounts or secrets."""
from pathlib import Path
import io,json,os,sys,tempfile,time,unittest
from unittest.mock import patch

ROOT=Path(__file__).resolve().parent
API=Path(os.environ.get('UZENET_API_SOURCE',ROOT.parents[1]/'uzenet-api'))
sys.path[:0]=[os.environ.get('UZENET_AGREEMENT_CODE_DIR',str(ROOT/'staged/api'))]+([os.environ['UZENET_AGREEMENT_DEPENDENCIES']] if os.environ.get('UZENET_AGREEMENT_DEPENDENCIES') else [])+[str(API)]
from account_store import AccountStore
import signup_terms as terms
from app import UzeNetApplication
from signup_email import token_digest

original_init=AccountStore.__init__
def fixture_init(self,*args,**kwargs):
    if len(args)<3:kwargs.setdefault('schema_path',str(API/'schema.sql'))
    original_init(self,*args,**kwargs)
AccountStore.__init__=fixture_init

def config(root,**extra):
    return dict({'UZENET_DB_PATH':str(root/'accounts.db'),'UZENET_DEVICE_PEPPER':'p'*40,
                 'UZENET_SESSION_SECRET':'s'*40,'UZENET_SCRYPT_N':'1024','UZENET_COOKIE_SECURE':'0',
                 'UZENET_CERT_DOWNLOAD_DIR':str(root/'certs'),'UZENET_ROM_DIR':str(root/'roms'),
                 'UZENET_EMAIL_VERIFICATION_REQUIRED':'0','UZENET_REGISTRATION_MODE':'open',
                 'UZENET_TURNSTILE_SITEKEY':'fixture-only','TURNSTILE_VERIFIER':lambda token,ip:token=='human'},**extra)

def request(app,path,body=None):
    raw=json.dumps(body).encode() if body is not None else b'';captured={}
    environ={'REQUEST_METHOD':'GET' if body is None else 'POST','PATH_INFO':path,'QUERY_STRING':'',
             'REMOTE_ADDR':'192.0.2.25','CONTENT_TYPE':'application/json','CONTENT_LENGTH':str(len(raw)),
             'wsgi.input':io.BytesIO(raw)}
    def start(status,headers):captured.update(status=int(status.split()[0]),headers=dict(headers))
    result=json.loads(b''.join(app(environ,start)))
    return captured['status'],result

class AgreementTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory(prefix='uzenet-agreement-');self.root=Path(self.tmp.name)
        self.app=UzeNetApplication(config(self.root))
        self.signup={'display_name':'AgreePlayer','password':'fixture-password-only','turnstile_token':'human',
                     'terms_accepted':True,'terms_version':terms.VERSION}
    def tearDown(self):self.tmp.cleanup()
    def count(self,table):
        with self.app.store.connect() as db:return db.execute('SELECT COUNT(*) FROM '+table).fetchone()[0]
    def test_public_copy_matches_versioned_page(self):
        status,policy=request(self.app,'/api/service-agreement')
        self.assertEqual(status,200);self.assertEqual(policy,terms.public_agreement())
        html=(ROOT/'staged/site'/Path(policy['url']).name).read_text()
        self.assertIn(terms.DIGEST,html);self.assertIn(terms.VERSION,html)
        self.assertTrue(all(paragraph in html for paragraph in terms.PARAGRAPHS))
    def test_missing_false_forged_and_stale_acceptance_create_nothing(self):
        for accepted,version in ((None,None),(False,terms.VERSION),('true',terms.VERSION),(1,terms.VERSION),(True,'old')):
            status,result=request(self.app,'/api/register',dict(self.signup,terms_accepted=accepted,terms_version=version))
            self.assertEqual(status,400,result)
        self.assertEqual(self.count('users'),0);self.assertEqual(self.count('account_agreements'),0)
    def test_explicit_acceptance_recorded_atomically_and_login_does_not_reaccept(self):
        status,result=request(self.app,'/api/register',self.signup)
        self.assertEqual(status,201,result)
        with self.app.store.connect() as db:
            row=db.execute('SELECT * FROM account_agreements').fetchone()
            self.assertEqual(row['version'],terms.VERSION);self.assertEqual(row['terms_sha256'],terms.DIGEST)
            self.assertEqual(row['remote_ip'],'192.0.2.25');self.assertEqual(row['source'],'website')
            self.assertLess(abs(row['accepted_at']-time.time()),5)
            self.assertTrue(db.execute('SELECT 1 FROM user_permissions WHERE user_id=? AND permission=?',(row['user_id'],'browser.use')).fetchone())
        self.assertEqual(request(self.app,'/api/login',{'display_name':'AgreePlayer','password':'fixture-password-only'})[0],200)
        self.assertEqual(self.count('account_agreements'),1)
    def test_acceptance_failure_rolls_back_new_account(self):
        with patch.object(terms,'record',side_effect=RuntimeError('fixture failure')):
            with self.assertRaises(RuntimeError):self.app.store.register('RollBack','fixture-password-only',None,terms_accepted=True,terms_version=terms.VERSION)
        self.assertEqual(self.count('users'),0);self.assertEqual(self.count('account_agreements'),0)
    def test_email_verification_token_is_not_consumed_without_acceptance(self):
        token='a'*43
        self.app.signup_email.required=True;self.app.signup_email.available=True
        with self.app.store.connect() as db:db.execute('INSERT INTO signup_email_tokens VALUES(?,?,?)',(token_digest(token),'fixture@example.com',int(time.time())+600))
        status,_=request(self.app,'/api/register',dict(self.signup,email_token=token,terms_accepted=False))
        self.assertEqual(status,400);self.assertEqual(self.count('signup_email_tokens'),1)
        status,result=request(self.app,'/api/register',dict(self.signup,email_token=token))
        self.assertEqual(status,201,result);self.assertEqual(self.count('signup_email_tokens'),0)
    def test_existing_accounts_are_not_marked_as_having_accepted(self):
        self.app.store.register('Existing','fixture-password-only',None)
        self.app.store.initialize()
        self.assertEqual(self.count('account_agreements'),0)

if __name__=='__main__':unittest.main(verbosity=2)
