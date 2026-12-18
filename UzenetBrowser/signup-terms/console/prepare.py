#!/usr/bin/env python3
"""Add on-console acceptance to exact published client and live API baselines."""
from pathlib import Path
import importlib.util,textwrap
ROOT=Path(__file__).resolve().parent
TOOL=ROOT/'checkout/client-programs/UNTool'

def one(text,old,new):
    assert text.count(old)==1,old[:100]
    return text.replace(old,new,1)

def client(name,text):
    if name=='UNTool.c':
        spec=importlib.util.spec_from_file_location('policy',ROOT/'baseline/api/signup_terms.py')
        terms=importlib.util.module_from_spec(spec);spec.loader.exec_module(terms)
        lines=[]
        for paragraph in terms.PARAGRAPHS:lines+=textwrap.wrap(paragraph,70)+['']
        lines=lines[:-1];assert len(lines)==18
        screen='''/* Acceptance is explicit and scoped to this enrollment attempt. */
static u8 enrollment_agreement(void){
    UzenetEnrollSetAgreement(0);
    UiClear(); UI_PRINT(2,1,"UzeNet agreement: " UZENET_AGREEMENT_VERSION);
'''
        for row,line in enumerate(lines,3):
            if line:screen+='    UI_PRINT(2,'+str(row)+',"'+line+'");\n'
        screen+='''    UI_PRINT(2,22,"(A)[1] Agree and request certificate   (B)[2] Cancel");
    if(InputChooseAB()&BTN_B) return 0;
    UzenetEnrollSetAgreement(1);
    return 1;
}

'''
        text=one(text,'static void account_clear(void* data,u16 len){',screen+'static void account_clear(void* data,u16 len){')
        text=one(text,'static void __attribute__((unused)) do_enroll_uzenet(u8 pairing){',
                      'static void __attribute__((unused)) do_enroll_uzenet(u8 pairing){\n    UzenetEnrollSetAgreement(0);')
        return one(text,'\tif(!pairing && !InputInviteCode(invite)) return;',
                        '\tif(!pairing && !InputInviteCode(invite)) return;\n    if(!enrollment_agreement()) return;')
    if name=='uzenet_enroll.h':
        return one(text,'#define UZENET_ENROLL_PORT',
            '#define UZENET_AGREEMENT_VERSION "2026-12-14-v1"\n#define UZENET_AGREEMENT_SUFFIX " AGREE:" UZENET_AGREEMENT_VERSION\nvoid UzenetEnrollSetAgreement(u8 accepted);\n\n#define UZENET_ENROLL_PORT')
    if name=='uzenet_enroll.c':
        text=one(text,'static const char kIpdPrefix[] PROGMEM="+IPD,";',
            'static u8 agreement_accepted;\nvoid UzenetEnrollSetAgreement(u8 accepted){ agreement_accepted=accepted==1u; }\n\nstatic const char kIpdPrefix[] PROGMEM="+IPD,";')
        text=one(text,'    if(request_len>639u || !wait_send_prompt(request_len))',
            '    if(agreement_accepted) request_len+=sizeof(UZENET_AGREEMENT_SUFFIX)-1u;\n    if(request_len>639u || !wait_send_prompt(request_len))')
        return one(text,"    EspUartPut('\\n');",'    if(agreement_accepted) EspUartWrite_P(PSTR(UZENET_AGREEMENT_SUFFIX));\n    EspUartPut(\'\\n\');')
    if name=='untool_version.h':return one(text,'#define UNTOOL_BUILD 2026121405UL','#define UNTOOL_BUILD 2026121501UL')
    raise ValueError(name)

def api(name,text):
    if name=='signup_terms.py':
        return text+'''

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
'''
    if name=='uzenet-enroll-server.py':
        text=one(text,'from __future__ import annotations', 'from __future__ import annotations\nimport signup_terms')
        # Leave health and public updater requests outside enrollment consent.
        text=one(text,'            if not STORE.check_rate("enroll-ip", remote_ip, 900, 3600):',
            '            line, agreement_version = signup_terms.console_request(line)\n            if not STORE.check_rate("enroll-ip", remote_ip, 900, 3600):')
        if 'ConsoleAccounts(STORE, os.environ.get).handle(line, remote_ip)' in text:
            text=one(text,'ConsoleAccounts(STORE, os.environ.get).handle(line, remote_ip)',
                'ConsoleAccounts(STORE, os.environ.get).handle(line, remote_ip, terms_version=agreement_version)')
        return one(text,'            invite = ',
            '            if agreement_version is not None:\n                signup_terms.accept_enrollment(STORE, code, remote_ip, agreement_version)\n            invite = ')
    if name=='console_accounts.py':
        text=one(text,'def handle(self, line, remote_ip):',
            'def handle(self, line, remote_ip, *, terms_version=None):')
        return one(text,'                        pending_agreement(db, "console-email", digest)',
            '                        if terms_version is not None:\n                            from signup_terms import require_acceptance, remember\n                            require_acceptance(True, terms_version)\n                            remember(db, "console-email", digest, remote_ip, "console", row["expires_at"])\n                        pending_agreement(db, "console-email", digest)')
    raise ValueError(name)

def main():
    for name in ('UNTool.c','uzenet_enroll.h','uzenet_enroll.c','untool_version.h'):
        path=TOOL/name;new=client(name,path.read_text());path.write_text(new)
    for name in ('signup_terms.py','uzenet-enroll-server.py'):
        path=ROOT/'staged/api'/name;path.parent.mkdir(parents=True,exist_ok=True)
        path.write_text(api(name,(ROOT/'baseline/api'/name).read_text()))
    print('Prepared on-console disclaimer and versioned TLS acceptance')
if __name__=='__main__':main()
