"""Versioned recreational-service agreement and explicit signup acceptance."""
import hashlib
import json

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

def record(db,user_id,version,accepted_at,remote_ip,source='website'):
    require_acceptance(True,version)
    if source not in ('website','console'):raise ValueError('Invalid agreement source')
    db.execute('INSERT INTO account_agreements(user_id,version,terms_sha256,accepted_at,remote_ip,source) '
               'VALUES(?,?,?,?,?,?)',(user_id,VERSION,DIGEST,accepted_at,remote_ip,source))
