#!/usr/bin/env python3
"""Extend consent to account invitations while preserving existing-account enrollment."""
from pathlib import Path
import hashlib,json,shutil
ROOT=Path(__file__).resolve().parent

def one(text,old,new):
 if text.count(old)!=1:raise ValueError('Expected one source anchor: '+old[:90])
 return text.replace(old,new,1)

def transform(name,text):
 if name=='api/account_store.py':
  method='    def _redeem_invite_hash(' if '    def _redeem_invite_hash(' in text else '    def redeem_invite('
  start=text.index(method);end=text.index('\n    def ',start+10)
  part=text[start:end]
  part=one(part,'        recovery_code = self.new_recovery_code() if purpose == "account" else ""',
   '        if purpose == "account":\n            from signup_terms import invitation_pending\n            with self.connect() as db:invitation_pending(db, row)\n        recovery_code = self.new_recovery_code() if purpose == "account" else ""')
  part=one(part,'                    legacy_email = f"invite-',
   '                    invitation_pending(db, current)\n                    legacy_email = f"invite-')
  part=one(part,'                    user_id = int(cursor.lastrowid)',
   '                    user_id = int(cursor.lastrowid)\n                    from signup_terms import transfer as transfer_agreement\n                    transfer_agreement(db, user_id, "invitation", current["token_hash"])')
  text=text[:start]+part+text[end:]
  text=one(text,'        terms_source: str = "website",','        terms_source: str = "website", terms_authorization: tuple | None = None,')
  start=text.index('    def register(');end=text.index('\n    def ',start+10);part=text[start:end]
  part=one(part,'            db.execute("BEGIN IMMEDIATE")',
   '            db.execute("BEGIN IMMEDIATE")\n            if terms_authorization is not None:\n                from signup_terms import pending as pending_agreement\n                pending_agreement(db, *terms_authorization)')
  part=one(part,'            if terms_version is not None:\n                from signup_terms import record as record_agreement',
   '            if terms_authorization is not None:\n                from signup_terms import transfer as transfer_agreement\n                transfer_agreement(db, user_id, *terms_authorization)\n            elif terms_version is not None:\n                from signup_terms import record as record_agreement')
  return text[:start]+part+text[end:]
 if name=='api/app.py':
  return one(text,'            if path == "/api/service-agreement" and method == "GET":',
   '            if path == "/api/console-agreement" and method == "GET":\n                with self.store.connect() as db:\n                    enabled = bool(db.execute("SELECT 1 FROM sqlite_master WHERE type=\'table\' AND name=\'console_signup\'").fetchone())\n                return self._json(start_response, 200, {"console_email_available": enabled})\n\n            if path == "/api/console-agreement" and method == "POST":\n                data = self._read_json(environ)\n                return self._json(start_response, 200, signup_terms.approve_invitation(self.store, data, remote_ip))\n\n            if path == "/api/console-email-agreement" and method == "POST":\n                data = self._read_json(environ)\n                return self._json(start_response, 200, signup_terms.approve_console_email(self.store, data, remote_ip))\n\n            if path == "/api/service-agreement" and method == "GET":')
 if name=='api/uzenet-enroll-server.py':
  return one(text,'    STORE.expire_invites()',
   '    STORE.expire_invites()\n    with STORE.connect() as db:\n        db.execute("DELETE FROM pending_account_agreements WHERE expires_at<=?", (int(time.time()),))')
 if name=='api/console_accounts.py':
  text=one(text,'                    if valid:\n                        db.execute("UPDATE console_signup SET state=\'claimed\' WHERE token_hash=?", (digest,))',
   '                    if valid:\n                        from signup_terms import pending as pending_agreement\n                        pending_agreement(db, "console-email", digest)\n                        db.execute("UPDATE console_signup SET state=\'claimed\' WHERE token_hash=?", (digest,))')
  return one(text,'self.store.register(name, password, remote_ip, email_token=verified)',
   'self.store.register(name, password, remote_ip, email_token=verified, terms_authorization=("console-email", digest))')
 if name=='api/signup_email.py':
  return one(text,'                "It expires in 30 minutes. Do not share it. "',
   '                "Before completing signup, read and accept the service agreement at "\n                + self.origin + "/console-agreement.html. Choose Console email signup, "\n                "then enter this email address and code. Return to UNTool afterward.\\n\\n"\n                "It expires in 30 minutes. Do not share it. "')
 if name=='site/admin/admin.js':
  return one(text,'byId("inviteMsg").textContent=`${kind} created for ${result.invite.display_name}. Send the displayed code by private message.`;',
   'byId("inviteMsg").textContent=`${kind} created for ${result.invite.display_name}. Send the displayed code by private message.` + (result.invite.purpose === "account" ? " The recipient must first review and accept the agreement at https://uzenet.us/console-agreement.html, then enter the invitation on the console." : "");')
 raise ValueError(name)

def main():
 sources={'api/account_store.py':'api/account_store.py','api/app.py':'api/app.py','api/uzenet-enroll-server.py':'api/uzenet-enroll-server.py','site/admin/admin.js':'site/admin.js'}
 for target,source in sources.items():
  original=(ROOT/'baseline'/source).read_bytes();text=original.decode().replace('\r\n','\n')
  new=transform(target,text);blob=new.replace('\n','\r\n').encode() if b'\r\n' in original else new.encode()
  dest=ROOT/'staged'/target;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(blob)
 print('Prepared consent gates for new console/invitation accounts')
if __name__=='__main__':main()
