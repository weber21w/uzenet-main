"""Versioned recreational-service agreement and explicit signup acceptance."""
import hashlib
import json
import hmac
import time

VERSION = '2026-12-14-v1'
TITLE = 'UzeNet service agreement and activity logging notice'
PARAGRAPHS = (
    'UzeNet is an open-source, community-run project provided for fun, learning, and recreational use.',
    'I agree not to use UzeNet for unlawful, malicious, abusive, fraudulent, or other harmful purposes. This includes unauthorized access, attacks, harassment, spam, and misuse of third-party services.',
    'I understand and agree that network activity on or through UzeNet is logged for operating and securing the service and investigating abuse. Records may link my account and devices to connection times, IP addresses, destinations, ports, and outcomes.',
    'Logging records activity and connection metadata; it does not promise capture of every packet or the contents of pages, messages, or forms. Records are subject to configured storage and retention limits, and older records are deleted or recycled.',
    'Misuse may result in suspension or termination of access.',
)
DIGEST = hashlib.sha256(json.dumps({'version':VERSION,'title':TITLE,'paragraphs':PARAGRAPHS},
                                  ensure_ascii=True,separators=(',',':')).encode()).hexdigest()

def public_agreement():
    return dict(version=VERSION,title=TITLE,paragraphs=list(PARAGRAPHS),sha256=DIGEST,
                url='/service-agreement-'+VERSION+'.html')

def require_acceptance(accepted,version):
    from account_store import ValidationError
    if accepted is not True:
        raise ValidationError('Read and agree to the service agreement and activity logging notice to create an account.')
    if version!=VERSION:
        raise ValidationError('The service agreement has changed. Reload, review it, and agree before creating an account.')

def initialize(db):
    db.execute('''CREATE TABLE IF NOT EXISTS account_agreements (
        user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
        version TEXT NOT NULL, terms_sha256 TEXT NOT NULL,
        accepted_at INTEGER NOT NULL, remote_ip TEXT, source TEXT NOT NULL,
        PRIMARY KEY(user_id,version))''')
    db.execute('''CREATE TABLE IF NOT EXISTS pending_account_agreements (
        kind TEXT NOT NULL, target_hash TEXT NOT NULL, version TEXT NOT NULL,
        terms_sha256 TEXT NOT NULL, accepted_at INTEGER NOT NULL,
        remote_ip TEXT, source TEXT NOT NULL, expires_at INTEGER NOT NULL,
        PRIMARY KEY(kind,target_hash,version))''')
    db.execute('DELETE FROM pending_account_agreements WHERE expires_at<=?',(int(time.time()),))


def record(db,user_id,version,accepted_at,remote_ip,source='website'):
    require_acceptance(True,version)
    if source not in ('website','console','console-invitation','console-guest','console-email'):raise ValueError('Invalid agreement source')
    db.execute('INSERT INTO account_agreements(user_id,version,terms_sha256,accepted_at,remote_ip,source) '
               'VALUES(?,?,?,?,?,?)',(user_id,VERSION,DIGEST,accepted_at,remote_ip,source))

CONSOLE_URL = 'uzenet.us/console-agreement.html'

def remember(db,kind,key,remote_ip,source,expires_at):
    now=int(time.time())
    db.execute('DELETE FROM pending_account_agreements WHERE expires_at<=?',(now,))
    db.execute('INSERT OR IGNORE INTO pending_account_agreements '
               '(kind,target_hash,version,terms_sha256,accepted_at,remote_ip,source,expires_at) '
               'VALUES(?,?,?,?,?,?,?,?)',(kind,key,VERSION,DIGEST,now,remote_ip,source,expires_at))

def pending(db,kind,key):
    from account_store import ValidationError
    row=db.execute('SELECT * FROM pending_account_agreements WHERE kind=? AND target_hash=? '
                   'AND version=? AND terms_sha256=? AND expires_at>?',
                   (kind,key,VERSION,DIGEST,int(time.time()))).fetchone()
    if not row:
        raise ValidationError('Read and agree at '+CONSOLE_URL+'; then retry.')
    return row

def invitation_pending(db,invitation):
    from account_store import ValidationError
    try:return pending(db,'invitation',invitation['token_hash'])
    except ValidationError:
        # Persistent guest setup uses a private pairing token, but its public
        # TV code can be displayed safely and used for recipient approval.
        if invitation['note']=='Guest device registration' and db.execute(
                "SELECT 1 FROM sqlite_master WHERE type='table' AND name='device_pairing'").fetchone():
            pair=db.execute('SELECT user_code FROM device_pairing WHERE invite_id=? '
                            'AND expires_at>?',(invitation['id'],int(time.time()))).fetchone()
            if pair:raise ValidationError('Agree at '+CONSOLE_URL+' code '+pair['user_code']) from None
        raise

def transfer(db,user_id,kind,key):
    receipt=pending(db,kind,key)
    record(db,user_id,receipt['version'],receipt['accepted_at'],receipt['remote_ip'],receipt['source'])
    db.execute('DELETE FROM pending_account_agreements WHERE kind=? AND target_hash=?',(kind,key))

def approve_invitation(store,data,remote_ip):
    from account_store import AuthenticationError,ValidationError
    require_acceptance(data.get('terms_accepted'),data.get('terms_version'))
    value=str(data.get('invitation_code','')).strip().replace('-','').upper()
    if not store.check_rate('agreement.ip',remote_ip,20,3600):raise ValidationError('Too many agreement attempts. Try later.')
    if not store.check_rate('agreement.code',hashlib.sha256(value.encode()).hexdigest(),8,3600):raise ValidationError('Too many agreement attempts. Try later.')
    now=int(time.time());public_invite=None
    with store.connect() as db:
        db.execute('BEGIN IMMEDIATE')
        if len(value)==8:
            if not db.execute("SELECT 1 FROM sqlite_master WHERE type='table' AND name='device_pairing'").fetchone():
                raise AuthenticationError('Invitation or TV code is invalid or expired.')
            pair=db.execute("SELECT p.token_hash AS pairing_hash,i.* FROM device_pairing p "
                            "JOIN account_invites i ON i.id=p.invite_id WHERE p.user_code=? "
                            "AND p.state='approved' AND p.expires_at>? AND i.note='Guest device registration'",
                            (value,now)).fetchone()
            row=pair
            if row:
                from device_pairing import PairingStore
                # Compute only; do not initialize another DB writer while the
                # approval transaction holds its lock.
                pairs=PairingStore.__new__(PairingStore);pairs.store=store
                public_invite=pairs._invite(row['pairing_hash'])
        else:
            digest=store.invite_digest(value)
            row=db.execute('SELECT * FROM account_invites WHERE token_hash=?',(digest,)).fetchone()
        if not row or row['purpose']!='account' or row['state']!='new' or row['expires_at']<=now:
            raise ValidationError('Invitation or TV code is invalid or expired, or belongs to an existing account.')
        source='console-guest' if row['note']=='Guest device registration' else 'console-invitation'
        remember(db,'invitation',row['token_hash'],remote_ip,source,row['expires_at'])
        result=dict(ok=True,display_name=row['display_name'],message='Agreement saved. Return to the console and enter or retry your invitation.')
        if public_invite:result['invitation_code']=public_invite
        return result

def approve_console_email(store,data,remote_ip):
    from account_store import AuthenticationError,ValidationError
    from signup_email import normalize_email
    require_acceptance(data.get('terms_accepted'),data.get('terms_version'))
    email=normalize_email(str(data.get('email','')));code=str(data.get('email_code',''))
    key=hashlib.sha256(email.encode()).hexdigest()
    if not store.check_rate('agreement-email.ip',remote_ip,10,3600) or not store.check_rate('agreement-email.address',key,5,1800):
        raise ValidationError('Too many agreement attempts. Try later.')
    now=int(time.time());valid=False
    with store.connect() as db:
        db.execute('BEGIN IMMEDIATE')
        if db.execute("SELECT 1 FROM sqlite_master WHERE type='table' AND name='console_signup'").fetchone():
            row=db.execute("SELECT * FROM console_signup WHERE email=? AND expires_at>? "
                           "AND state='pending' AND attempts<5 ORDER BY expires_at DESC LIMIT 1",(email,now)).fetchone()
            if row:
                db.execute('UPDATE console_signup SET attempts=attempts+1 WHERE token_hash=?',(row['token_hash'],))
                expected=hmac.new(store.device_pepper,('console-code:'+row['token_hash']+':'+code).encode(),hashlib.sha256).hexdigest()
                valid=len(code)==8 and code.isascii() and code.isdigit() and hmac.compare_digest(row['code_hash'],expected)
                if valid:remember(db,'console-email',row['token_hash'],remote_ip,'console-email',row['expires_at'])
    if not valid:raise AuthenticationError('Console email code is invalid or expired.')
    return dict(ok=True,message='Agreement saved. Return to UNTool and complete signup using the same email code.')


def console_request(line):
    """Legacy requests retain their existing recipient-approval path."""
    if ' AGREE:' not in line:return line,None
    request,version=line.rsplit(' AGREE:',1)
    require_acceptance(True,version)
    if not request.startswith(('UZENROLL2 ','UZPAIR2 ','UZACCOUNT2 ')):
        from account_store import ValidationError
        raise ValidationError('Invalid agreement request.')
    return request,version

def accept_enrollment(store,code,remote_ip,version):
    """The TLS client sent the exact version only after its Agree prompt."""
    require_acceptance(True,version)
    from account_store import AuthenticationError
    with store.connect() as db:
        db.execute('BEGIN IMMEDIATE')
        row=db.execute('SELECT * FROM account_invites WHERE token_hash=?',
                       (store.invite_digest(code),)).fetchone()
        if not row:raise AuthenticationError('Invalid invitation.')
        if row['purpose']=='account' and row['state']=='new' and row['expires_at']>int(time.time()):
            remember(db,'invitation',row['token_hash'],remote_ip,'console',row['expires_at'])
